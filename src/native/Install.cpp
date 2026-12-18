// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads wrapped (low_level): each entry runs the client's load through the link the core keeps
// for it and joins the retail rows to it (native/TableLoads.cpp).

#include "native/Install.hpp"

#include "Guard.hpp"
#include "decode/Stopwatch.hpp"
#include "native/Natives.hpp"
#include "schemas/sound/KitServer.hpp"
#include "tables/NativeTable.hpp"
#include "tables/DisplayTables.hpp"
#include "tables/ItemVisualTables.hpp"
#include "tables/LightTables.hpp"
#include "tables/ParticleColorTables.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceTables.hpp"
#include "tables/SoundTables.hpp"
#include "tables/SpellVisualTables.hpp"

#include "wxl/Hook.hpp"
#include "wxl/Log.hpp"
#include "wxl/offsets/SI2.hpp"
#include "wxl/offsets/free/S.hpp"
#include "wxl/offsets/free/T.hpp"

#include <cstdio>

namespace wxl_db2
{
    namespace
    {
        wxl::Hook<void(__cdecl*)()> g_spellVisualsInitialize;
        wxl::Hook<void(__cdecl*)(int32_t)> g_transformLights;
        wxl::Hook<decltype(&sound::GetSoundKitDef)> g_getSoundKitDef;
        wxl::Hook<void(__cdecl*)()> g_initZoneIntros;

        // SI2::InitZoneIntros sizes the intro delays by SoundEntries' largest id: widened again to the kits served.
        void __cdecl InitZoneIntros()
        {
            g_initZoneIntros();
            sound::WidenIntroDelays();
        }

        // SpellVisualsInitialize (WowClientInit 0x004042A7, after StaticDBLoadAll) builds the model attach list of each
        // kit from SpellVisualKitModelAttach (SpellVisualsInitializeModelAttachLookup 0x007FBE90): the retail kits'
        // lists counted after it, as PlaySpellVisualKit reads them (SpellVisualsGetModelAttachRecCount 0x007FA9F0).
        void __cdecl SpellVisualsInitialize()
        {
            g_spellVisualsInitialize();
            const tables::RetailKits kits = tables::JoinedRetailKits();
            if (!kits.count)
                return;
            const auto count = reinterpret_cast<uint32_t(__cdecl*)(uint32_t)>(wxl::offsets::SpellVisualsGetModelAttachRecCount);
            uint32_t listed = 0, rows = 0;
            for (uint32_t i = 0; i < kits.count; ++i)
                if (const uint32_t n = count(static_cast<uint32_t>(kits.ids[i])))
                    ++listed, rows += n;
            const bool ready = listed == kits.withAttaches && rows == kits.attaches;
            char text[256];
            std::snprintf(text, sizeof text, "spell visuals: SpellVisualsInitialize listed the model attaches of %u of the %u "
                          "retail kits (%u rows; the join made %u kits with %u rows): %s", listed, kits.count, rows,
                          kits.withAttaches, kits.attaches, ready ? "the tables were ready" : "NOT the joined tables");
            if (ready)
                wxl::Log::Info("{}", text);
            else
                wxl::Log::Warn("{}", text);
        }

        // TransformLights (0x007EB010, cdecl; InitLights 0x007EB060 at the end of ClientDBInitialize jumps to it) turns the
        // table coordinates of every Light record into game coordinates in place, once, after the client loaded its tables:
        // the retail Light, LightParams and LightSkybox rows, in game coordinates already, join after it (tables/LightTables.hpp).
        void __cdecl TransformLights(int32_t transform)
        {
            g_transformLights(transform);
            tables::JoinClientLights();
        }

        void LogLoad(bool warning, const char* text)
        {
            if (warning)
                wxl::Log::Warn("{}", text);
            else
                wxl::Log::Info("{}", text);
        }

        // Each hook is attached as its guarded entry (Guard.hpp): the client calls it and unwinds nothing, an exception
        // out of an entry would end the game where the client's own table could have stayed.
        template <class H, class F>
        bool Attach(H& hook, const char* name, uintptr_t address, F* with)
        {
            if (hook.Attach(name, address, with))
                return true;
            wxl::Log::Warn("{}: not hooked", name);
            return false;
        }

        /// A table load and the entry Wrap attaches in place of the client's function.
        struct Wrapped
        {
            native::Load load;
            native::LoadFn with;
        };

        /// One table load wrapped: its entry in place of the client's function, attached with native::Link(load) as its
        /// link, which the core keeps at the next link of the chain and the entry calls. Unhooked, the link stays null
        /// and the entry calls the client's function at its address.
        void Wrap(const Wrapped& w)
        {
            const char* name = native::Name(w.load);
            if (!wxl::AttachLink(name, native::Address(w.load), w.with, native::Link(w.load)))
                wxl::Log::Warn("{}: not hooked", name);
        }

        // The wrapped loads' times, in the order the client calls them (StaticDBLoadAll 0x006337D0, its main thread).
        double g_loadsMs = 0;
        uint32_t g_loads = 0;

        /// A wrapped table load timed whole: the client's own file, the retail rows and the tables they need (their
        /// own lines come first), one line after it.
        template <auto Fn>
        struct Timed;

        template <class... A, void(__fastcall* Fn)(A...)>
        struct Timed<Fn>
        {
            static inline const char* name = "";

            static void __fastcall Call(A... args)
            {
                const Stopwatch watch;
                Fn(args...);
                const double ms = watch.Ms();
                g_loadsMs += ms;
                ++g_loads;
                wxl::Log::Info("time: {} took {:.2f} ms (the client's file, the retail rows and the tables they need); "
                               "{:.2f} ms in the {} wrapped loads so far", name, ms, g_loadsMs, g_loads);
            }
        };

        /// The entry Wrap attaches for `fn`: guarded (Guard.hpp), then timed under the hook's name.
        template <auto Guarded>
        auto TimedEntry(const char* name)
        {
            Timed<Guarded>::name = name;
            return &Timed<Guarded>::Call;
        }
    }

/// The table load `load` (a native::Load) and its entry `fn` (in native::) guarded, then timed under the client's
/// function's name.
#define WXL_DB2_WRAPPED(load, fn) \
    (Wrapped{native::Load::load, TimedEntry<WXL_DB2_ENTRY(native::fn)>(native::Name(native::Load::load))})

    void InstallNative(const Db2Settings& s)
    {
        namespace off = wxl::offsets;
        if (!s.NativeTables)
            return;
        tables::SetLog(&LogLoad);
        // Engine stage: in place before the client's static tables load (StaticDBLoadAll, after the archives open).
        // The liquid and ground effect tables: the client's rows, then the retail rows of the ids its files lack.
        const Wrapped engine[] = {
            WXL_DB2_WRAPPED(LiquidType, WowClientDB_Common_LiquidTypeRec_Load),
            WXL_DB2_WRAPPED(LiquidMaterial, WowClientDB_Common_LiquidMaterialRec_Load),
            WXL_DB2_WRAPPED(GroundEffectTexture, WowClientDB_Common_GroundEffectTextureRec_Load),
            WXL_DB2_WRAPPED(GroundEffectDoodad, WowClientDB_Common_GroundEffectDoodadRec_Load),
        };
        for (const Wrapped& w : engine)
            Wrap(w);

        // The sound tables: the client's rows, then the retail rows of the ids its files lack.
        tables::SetFootstepLog(&LogLoad);
        const Wrapped sounds[] = {
            WXL_DB2_WRAPPED(ZoneMusic, WowClientDB_Common_ZoneMusicRec_Load),
            WXL_DB2_WRAPPED(SoundAmbience, WowClientDB_Common_SoundAmbienceRec_Load),
            WXL_DB2_WRAPPED(ZoneIntroMusicTable, WowClientDB_Common_ZoneIntroMusicTableRec_Load),
            WXL_DB2_WRAPPED(TerrainType, WowClientDB_Common_TerrainTypeRec_Load),
            WXL_DB2_WRAPPED(TerrainTypeSounds, WowClientDB_Common_TerrainTypeSoundsRec_Load),
            WXL_DB2_WRAPPED(FootstepTerrainLookup, WowClientDB_Common_FootstepTerrainLookupRec_Load),
        };
        for (const Wrapped& w : sounds)
            Wrap(w);

        // The display tables and Emotes: the client's rows, then the retail rows of the ids its files lack (with
        // RetailDisplayOverrides, retail rows in CreatureDisplayInfo and CreatureModelData replace the client's rows of
        // the same ids); an added display or extra row the client could not draw leaves the index, and so does every extra
        // row of a race ChrRaces lacks, its own included, with a warning per race (tables/DisplayTables.hpp).
        tables::SetDisplayLog(&LogLoad);
        tables::SetRetailDisplayOverrides(s.RetailDisplayOverrides);
        const Wrapped displays[] = {
            WXL_DB2_WRAPPED(CreatureDisplayInfo, WowClientDB_Common_CreatureDisplayInfoRec_Load),
            WXL_DB2_WRAPPED(CreatureDisplayInfoExtra, WowClientDB_Common_CreatureDisplayInfoExtraRec_Load),
            WXL_DB2_WRAPPED(CreatureModelData, WowClientDB_Common_CreatureModelDataRec_Load),
            WXL_DB2_WRAPPED(GameObjectDisplayInfo, WowClientDB_Common_GameObjectDisplayInfoRec_Load),
            WXL_DB2_WRAPPED(Emotes, WowClientDB_Common_EmotesRec_Load),
        };
        for (const Wrapped& w : displays)
            Wrap(w);

        // ChrRaces: the client's rows, then the retail races it lacks, those past 32 by their PlayableRaceBit
        // (tables/RaceTables.hpp). It loads before the display tables (StaticDBLoadAll 0x006337D0), so an added race's
        // extra rows stay usable, and before the character component sizes its variations by its largest id
        // (WowClientInit: ClientDBInitialize 0x0040414B, then CVar::RegisterCharacterComponent 0x0040417C).
        // Then CharBaseInfo, loaded before it: the retail classes of the races its file has no row for
        // (tables/RaceClassTables.hpp).
        tables::SetRetailRaces(s.RetailRaces, s.RetailRacesPast32);
        tables::SetRaceLog(&LogLoad);
        tables::SetRetailRaceClasses(s.RetailRaces && s.RetailRaceClasses);
        tables::SetRaceClassLog(&LogLoad);
        Wrap(WXL_DB2_WRAPPED(ChrRaces, WowClientDB_Common_ChrRacesRec_Load));

        // The spell visual tables: the client's rows, the retail rows of the retail visuals replacing those of their ids
        // (tables/SpellVisualTables.hpp); then the check after the client built its model attach lists.
        tables::SetRetailSpellVisuals(s.RetailSpellVisuals);
        tables::SetRetailSpellMissiles(s.RetailSpellMissiles);
        tables::SetRetailSpellAnimations(s.RetailSpellAnimations);
        tables::SetRetailSpellAttachments(s.RetailSpellAttachments);
        tables::SetRetailSpellMoments(s.RetailSpellMoments);
        tables::SetRetailLoneKits(s.RetailLoneKits);
        tables::SetSpellVisualLog(&LogLoad);
        const Wrapped visuals[] = {
            WXL_DB2_WRAPPED(SpellVisual, WowClientDB_Common_SpellVisualRec_Load),
            WXL_DB2_WRAPPED(SpellVisualKit, WowClientDB_Common_SpellVisualKitRec_Load),
            WXL_DB2_WRAPPED(SpellVisualEffectName, WowClientDB_Common_SpellVisualEffectNameRec_Load),
            WXL_DB2_WRAPPED(SpellVisualKitModelAttach, WowClientDB_Common_SpellVisualKitModelAttachRec_Load),
        };
        if (s.RetailSpellVisuals)
        {
            for (const Wrapped& w : visuals)
                Wrap(w);
            Attach(g_spellVisualsInitialize, "SpellVisualsInitialize", off::SpellVisualsInitialize,
                   WXL_DB2_ENTRY(SpellVisualsInitialize));
        }

        // The weapon enchantment visual tables: the client's rows, the retail visuals and enchantments winning over those
        // of their ids (tables/ItemVisualTables.hpp).
        tables::SetRetailItemVisuals(s.RetailItemVisuals, static_cast<uint32_t>(s.ItemVisualMaxEmitters));
        tables::SetItemVisualLog(&LogLoad);
        const Wrapped items[] = {
            WXL_DB2_WRAPPED(ItemVisualEffects, WowClientDB_Common_ItemVisualEffectsRec_Load),
            WXL_DB2_WRAPPED(ItemVisuals, WowClientDB_Common_ItemVisualsRec_Load),
            WXL_DB2_WRAPPED(SpellItemEnchantment, WowClientDB_Common_SpellItemEnchantmentRec_Load),
        };
        if (s.RetailItemVisuals)
            for (const Wrapped& w : items)
                Wrap(w);

        // ParticleColor: the client's rows, the retail rows winning over those of their ids (tables/ParticleColorTables.hpp),
        // for the ParticleColorID of a retail item display (ReplaceParticleColor 0x004EA9E0 paints an id the table lacks
        // green).
        tables::SetRetailParticleColors(s.RetailParticleColors);
        tables::SetParticleColorLog(&LogLoad);
        if (s.RetailParticleColors)
            Wrap(WXL_DB2_WRAPPED(ParticleColor, WowClientDB_Common_ParticleColorRec_Load));

        // Light, LightParams and LightSkybox: the client's rows, the retail rows of the ids it lacks joined after its
        // TransformLights (tables/LightTables.hpp): the lights of the maps its Light.dbc lights none of, their sets and
        // skyboxes.
        tables::SetRetailLights(s.RetailLights);
        tables::SetLightLog(&LogLoad);
        if (s.RetailLights)
            Attach(g_transformLights, "TransformLights", off::TransformLights, WXL_DB2_ENTRY(TransformLights));

        // A sound id the client's SoundEntries lacks: the retail kit of that id, built into the engine's own kits.
        Attach(g_getSoundKitDef, "SI2::GetSoundKitDef", off::SI2::GetSoundKitDef, WXL_DB2_ENTRY(sound::GetSoundKitDef));
        Attach(g_initZoneIntros, "SI2::InitZoneIntros", off::SI2::InitZoneIntros, WXL_DB2_ENTRY(InitZoneIntros));
        wxl::Log::Info("sound: ids SoundEntries lacks are served from SoundKit.db2 and SoundKitEntry.db2 "
                       "(loaded on the first such id); the sound tables add their retail rows as they load");
    }
}
