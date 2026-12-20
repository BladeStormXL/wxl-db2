// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables and the client's rows they make.
//
// Retail splits a visual over eight tables: SpellVisual (the visual), SpellVisualEvent (when each kit plays, on whom:
// relationship SpellVisualID), SpellVisualKit, SpellVisualKitEffect (what a kit does: relationship
// ParentSpellVisualKitID, EffectType + Effect), SpellVisualKitModelAttach (a model on an attachment),
// SpellVisualEffectName (the model's FileDataID), SpellVisualAnim (an animation) and SpellVisualMissile (the visual's
// projectiles: relationship SpellVisualMissileSetID), with AnimKitSegment (the segments of the animation kit a
// SpellVisualAnim row names) and AnimationData (each animation's fallback) for the animations. The client 3.3.5 holds a visual as one SpellVisual row naming one
// kit per moment and one projectile, a kit as one SpellVisualKit row (one sound, one animation, effect slots) and its
// SpellVisualKitModelAttach rows, and the models as SpellVisualEffectName rows by path. Build turns the first into the
// second, from the visuals the files hold, through what they reach: see
// wxl_docs/extensions/wxl-db2/retail-conversions.md.

#pragma once

#include "catalog/Catalog.hpp"
#include "table/Db2Table.hpp"
#include "tables/SpellVisualRecords.hpp"

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace wxl_db2::spellvisual
{
    /// The thirteen retail tables, held from the catalogue (12.1.7 layouts; any layout hash of the same fields: an
    /// export rewrites them). The handles live as long as this object: a store that only translates the tables keeps it
    /// on its stack, so the tables are let go when it is done.
    class RetailTables
    {
    public:
        enum Index : uint8_t
        {
            Visual,
            Event,
            Kit,
            KitEffect,
            ModelAttach,
            EffectName,
            Anim,
            Missile, // optional: without it no visual has a projectile (MissileError says why)
            AnimSegment, // optional: AnimKitSegment; without it an animation by AnimKit is not carried
            AnimData,    // optional: AnimationData (retail); without it an animation past the client's is not carried
            Positioner,      // optional, the three together: Positioner, PositionerState, PositionerStateEntry; without
            PositionerState, // them a model attach placed by a positioner stays on the retail origin (-1)
            PositionerEntry,
            Count,
        };

        /// From the client's files (SpellVisual.db2 ..., DB2FilesClient\ before DBFilesClient\), held through the catalogue.
        /// False, with `error`, when one of the seven first is absent or does not decode: then none is used.
        /// SpellVisualMissile absent or not decoding leaves the visuals without projectiles (HasMissiles false,
        /// MissileError why); the animation and positioner tables absent leave those parts out.
        bool Load(std::string* error);
        /// From bytes in memory (tests), in Index order, decoded with the catalogue's definitions and held by this
        /// object alone; an empty entry past the seven first: that table is absent.
        bool LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error);

        /// The table of `i`; an absent optional table reads as one of no row and no field.
        const Table& operator[](Index i) const { return *m_tables[i]; }
        static const char* FileName(Index i);
        bool HasMissiles() const { return m_missiles; }
        /// AnimKitSegment and AnimationData loaded (each optional: an older export may lack them).
        bool HasAnimSegments() const { return m_segments; }
        bool HasAnimData() const { return m_animData; }
        /// Positioner, PositionerState and PositionerStateEntry loaded (optional, the three or none).
        bool HasPositioners() const { return m_positioners; }
        const std::string& MissileError() const { return m_missileError; }

    private:
        /// Takes the tables read: the optional ones absent set their flag off, the positioner tables stay together.
        void Keep(catalog::Held (&held)[Count]);

        catalog::Held m_tables[Count];
        bool m_missiles = false;
        bool m_segments = false;
        bool m_animData = false;
        bool m_positioners = false;
        std::string m_missileError;
    };

    /// What the translation could not carry, counted
    /// (wxl_docs/extensions/wxl-db2/retail-conversions.md lists each).
    struct Lost
    {
        uint32_t extraKits = 0;        // events whose slot another event already filled (3.3.5: one kit a moment)
        uint32_t unknownEvents = 0;    // events of a moment / target the client has no slot for
        uint32_t missiles = 0;         // visuals whose missile set is not carried (no SpellVisualMissile table, missiles
                                       // off, or a set without rows)
        uint32_t flags = 0;            // visuals with retail flags the client does not read (past kClientVisualFlags),
                                       // or with any flag when missiles are off
        uint32_t extraMissiles = 0;    // a missile set's rows after its first (3.3.5: one projectile a visual)
        uint32_t missilePositioners = 0; // projectiles placed by a cast or impact positioner (visual or missile row)
        uint32_t missileMotions = 0;   // projectile motions the client's SpellMissileMotion lacks (none then)
        uint32_t modellessMissiles = 0; // projectiles whose effect name draws neither a model nor a weapon (none then)
        uint32_t missileFlags = 0;     // projectiles with flags past the follow-ground bits (kClientMissileFlags)
        uint32_t rawAttachments = 0;   // projectiles whose attachments the client's index table cannot name: carried
                                       // as raw attachment ids (visual flag 0x200), counted
        uint32_t extraSounds = 0;      // a kit's sounds after its first
        uint32_t extraAnims = 0;       // a kit's animations after its first
        uint32_t animKits = 0;         // kit animations not carried: by an AnimKit whose first segment gives nothing the
                                       // client plays, or past the client's AnimationData with no fallback within it
        uint32_t animSegments = 0;     // kit animations carried as their AnimKit's first segment (RetailSpellAnimations)
        uint32_t animFallbacks = 0;    // kit animations past the client's AnimationData carried as their retail
                                       // AnimationData fallback (RetailSpellAnimations)
        uint32_t procedures = 0;       // procedural effects (SpellProceduralEffect: other indexes)
        uint32_t cameras = 0;          // camera effects (CameraEffect: no proven CameraShakes match)
        uint32_t otherEffects = 0;     // effect types 4 and 7..20
        uint32_t unscaledAttaches = 0; // model attaches whose scale is not carried: not a positive number, or no free id
                                       // left for a copy of their effect name (the client's attach has no scale field)
        uint32_t positioners = 0;      // model attaches placed by a positioner the client cannot follow: not its
                                       // origin-on-an-attachment form (RetailSpellAttachments), or a transform lost
        uint32_t positionedAttaches = 0; // origin (-1) attaches placed by a positioner on an attachment of the unit,
                                         // carried on that attachment (RetailSpellAttachments)
        uint32_t mergedKits = 0;       // kits of a filled moment whose effects join the moment's kit (RetailSpellMoments)
        uint32_t channelsFromPrecast = 0; // visuals without a channel kit given their precast kit as one: a spell
                                          // the client channels and retail does not (Blizzard; RetailSpellMoments)
        uint32_t areaModels = 0;       // persistent area kits given their first model attach as their world effect,
                                       // the model the client's dynamic object draws (RetailSpellMoments)
        uint32_t virtualAttaches = 0;  // attaches on a retail virtual attachment models lack (56 VirtualSpellDirected),
                                       // carried on its real counterpart (38 SpellHandDirected; RetailSpellAttachments)
        uint32_t delayedAttaches = 0;  // model attaches with a start delay
        uint32_t sharedAttaches = 0;   // model attaches another kit already names (3.3.5: one parent)
        uint32_t originAttaches = 0;   // retail origin (-1) attaches of a state or channel kit made Base (19): carried, counted
        uint32_t loneKits = 0;         // kits of the file no visual reaches, made (RetailLoneKits): an emote's prop kit
        uint32_t foldedNames = 0;      // effect names given the scale of every attach naming them (no copy)
        uint32_t scaleCopies = 0;      // effect names copied, with a new id, for the attaches of one scale
        uint32_t missingRows = 0;      // ids an event, effect, attach or missile names that its table lacks
        uint32_t modellessNames = 0;   // effect names without a model (a texture alone)
        uint32_t unnamedModels = 0;    // models no name table names when the tables load (the fallback path)
    };

    /// The client's rows made from the retail tables, by table, ids as Blizzard numbers them (but the copies of effect
    /// names that carry an attach's scale: Builder::ScaleNames, ids past the largest of the joined table).
    struct Built
    {
        std::vector<client::SpellVisualRec> visuals;
        std::vector<client::SpellVisualKitRec> kits;
        std::vector<client::SpellVisualKitModelAttachRec> attaches;
        std::vector<client::SpellVisualEffectNameRec> names;
        /// The texts the names point at (path and name of each, in `names` order).
        std::vector<std::string> paths, labels;
        uint32_t missiles = 0; // visuals made with a projectile
        Lost lost;
    };

    /// The attachment ids the client names its projectile attachments by: SpellVisual m_missileAttachment and
    /// m_missileDestinationAttachment are an index into this table unless the visual's flag 0x200 makes them raw
    /// attachment ids (Wow.exe s_effectAttachmentIds 0x00ADAA20, read by CGUnit_C::HasAttachmentForEffect 0x0071A7F0
    /// and CGUnit_C::SetPrecastMissileModel 0x00722950, `and edi, 0x200` at 0x007229B8). Index 13 is the ranged
    /// weapon's (retail -2).
    constexpr int32_t kEffectAttachmentIds[16] = { 20, 34, 19, 21, 22, 17, 23, 24, 25, 15, 16, 37, 38, 22, 47, 48 };
    /// The visual flags the client reads (0x1, 0x4, 0x8, 0x10, 0x20, 0x40, 0x100), the same meaning in both clients:
    /// 9 296 of the 9 392 visuals both hold have the same flags
    /// (wxl_docs/extensions/wxl-db2/retail-conversions.md).
    constexpr uint32_t kClientVisualFlags = 0x17D;
    /// The visual flag that makes the projectile attachments raw attachment ids (set by Build alone).
    constexpr uint32_t kRawAttachments = 0x200;
    /// The projectile flags the client keeps as its follow-ground flags (CMissile m_motionFlags: 0x1, 0x4, 0x8 read;
    /// 0x2 unread).
    constexpr uint32_t kClientMissileFlags = 0xF;

    /// The client's projectile attachment for a retail attachment id: -1 kept (none), -2 the ranged weapon (13), else
    /// the first index of kEffectAttachmentIds naming it; kNoIndex when none does.
    constexpr int32_t kNoIndex = -100;
    int32_t MissileAttachmentIndex(int32_t retail);

    /// The attachment of the unit a retail positioner starts on (its first state's position entry: SrcType 0 the unit,
    /// SrcValType 1 an attachment; type 2 a positioner, followed), or kNoAttachment. `transformed`: the state adds a
    /// TransformMatrix (an offset the client's attach does not carry).
    constexpr int32_t kNoAttachment = -100;
    int32_t PositionerAttachment(const RetailTables& t, uint32_t positioner, bool* transformed = nullptr);

    /// The largest animation id the client's AnimationData holds (3.3.5 AnimationData.dbc: 506 rows, ids 0..505).
    constexpr int32_t kClientAnimMax = 505;

    /// The client's slot of a retail event (StartEvent, TargetType), proven on the visuals both clients hold
    /// (wxl_docs/extensions/wxl-db2/retail-conversions.md):
    /// the offset of the kit field in SpellVisualRec, or -1 when the client has none.
    int32_t SlotOf(uint32_t startEvent, uint32_t targetType);

    /// A FileDataID's model path, or false (`out` then holds the fallback "fdid\<id>.m2").
    using ModelNameFn = bool (*)(uint32_t fileDataId, char* out, uint32_t size);

    /// Whether the client's SpellMissileMotion holds a motion id: a motion it lacks is not carried (the client would
    /// fly the projectile by a script it does not have).
    using MotionKnownFn = bool (*)(uint32_t motionId);

    struct Options
    {
        /// The projectiles (SpellVisualMissile) and the visual flags the client reads (Db2Settings::RetailSpellMissiles).
        bool missiles = true;
        /// Null: every motion carried.
        MotionKnownFn motionKnown = nullptr;
        /// The kit animations retail gives by AnimKit (its first segment) or past the client's AnimationData (its retail
        /// fallbacks down to one the client has; Db2Settings::RetailSpellAnimations). Off: only the SpellVisualAnim ids
        /// the client's AnimationData holds.
        bool anims = true;
        /// Model attaches the client would put on the unit's feet (Db2Settings::RetailSpellAttachments): an origin (-1)
        /// attach a positioner places on an attachment of the unit goes on that attachment; an attach on the virtual
        /// attachment 56 (VirtualSpellDirected, no model has it) on 38 (SpellHandDirected). Off: as retail names them.
        bool attachments = true;
        /// The moments retail fills in ways the client does not play (Db2Settings::RetailSpellMoments): a second kit of
        /// a moment joins the first (its effects, sound and animation if the first has none); a visual without a
        /// channel kit plays its precast kit while channelling; a persistent area kit's first model becomes its world
        /// effect (the model of the area's dynamic object). Off: the first kit of a moment, as retail names them.
        bool moments = true;
        /// The kits of the file no visual reaches (Db2Settings::RetailLoneKits): the prop kits the client
        /// plays by their id on a unit and holds there (wxl-modern-m2's emote props: Emotes.SpellVisualKitID, the read
        /// 29521, the hammer and nail 87008, the crate 84024), made as kits that last on a unit (an origin attach on
        /// Base). Off: no kit beyond what the visuals reach (the build before).
        bool loneKits = true;
        /// With loneKits: the lone kits made (null: all of them; tests choose a few).
        bool (*loneKitWanted)(uint32_t kitId) = nullptr;
        /// The ids the client's own SpellVisualEffectName holds, or null (none). An effect name the client holds is not
        /// scaled in place, as its own rows may use it at its scale: its attaches of another scale get a copy. The
        /// copies' ids are past the largest of these and of the retail file's.
        const std::unordered_set<uint32_t>* clientNames = nullptr;
    };

    /// The rows the visuals of `t` reach (every SpellVisual row the file holds; a kit, attach or name no visual reaches
    /// is not made, but for the lone kits, Options::loneKits). The texts of `out.names` point into `out.paths` /
    /// `out.labels` (valid while `out` lives).
    void Build(const RetailTables& t, ModelNameFn name, Built& out, const Options& options = {});
}
