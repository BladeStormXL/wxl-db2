// SPDX-License-Identifier: GPL-3.0-or-later
// The display tables' bindings applied to the client's own table objects, and the rows kept usable: the added ones the
// client could not draw, and every extra row of a race ChrRaces lacks (one warning per race).

#include "tables/DisplayTables.hpp"

#include "tables/gen/CreatureDisplayInfoBinding.gen.hpp"
#include "tables/gen/CreatureDisplayInfoExtraBinding.gen.hpp"
#include "tables/gen/CreatureModelDataBinding.gen.hpp"
#include "tables/gen/EmotesBinding.gen.hpp"
#include "tables/gen/GameObjectDisplayInfoBinding.gen.hpp"

#include "decode/Stopwatch.hpp"

#include "wxl/offsets/free/G.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace wxl_db2::tables
{
    namespace
    {
        static_assert(sizeof(client::CreatureDisplayInfoRec) == bindings::kCreatureDisplayInfo.recordSize);
        static_assert(sizeof(client::CreatureDisplayInfoExtraRec) == bindings::kCreatureDisplayInfoExtra.recordSize);
        static_assert(sizeof(client::CreatureModelDataRec) == bindings::kCreatureModelData.recordSize);
        static_assert(sizeof(client::GameObjectDisplayInfoRec) == bindings::kGameObjectDisplayInfo.recordSize);
        static_assert(sizeof(client::EmotesRec) == bindings::kEmotes.recordSize);

        constexpr size_t kCount = static_cast<size_t>(DisplayTable::Count);
        const TableBinding* const kBindings[kCount] = {
            &bindings::kCreatureDisplayInfo,   &bindings::kCreatureDisplayInfoExtra, &bindings::kCreatureModelData,
            &bindings::kGameObjectDisplayInfo, &bindings::kEmotes,
        };
        Report g_reports[kCount];

        ClientTable View(void* db)
        {
            // Every WowClientDB<T> has one layout (DisplayRecords.hpp): any record type gives the same view.
            auto* d = static_cast<client::WowClientDB_Display<client::EmotesRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        size_t Index(DisplayTable t) { return static_cast<size_t>(t); }

        template <class T>
        T* Find(const client::WowClientDB_Display<T>& db, int32_t id)
        {
            if (!db.m_loaded || !db.m_recordsById || id < db.m_minID || id > db.m_maxID)
                return nullptr;
            return db.m_recordsById[id - db.m_minID];
        }

        template <class T>
        void Hide(client::WowClientDB_Display<T>& db, int32_t id)
        {
            if (Find(db, id))
                db.m_recordsById[id - db.m_minID] = nullptr;
        }

        LogFn g_displayLog = nullptr;
        bool g_retailDisplayOverrides = false;
    }

    bool LoadDisplayTableAlone(DisplayTable table, void* db, const char* file, int32_t line)
    {
        return LoadNative(*kBindings[Index(table)], View(db), file, line, g_reports[Index(table)]) == Outcome::Loaded;
    }

    void AddDisplayTable(DisplayTable table, void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        TableBinding binding = *kBindings[Index(table)];
        if (g_retailDisplayOverrides &&
            (table == DisplayTable::CreatureDisplayInfo || table == DisplayTable::CreatureModelData))
            binding.retailWins = true;
        AddNative(binding, View(db), stringBytes, file, line, g_reports[Index(table)]);
    }

    const Report& DisplayTableReport(DisplayTable table) { return g_reports[Index(table)]; }

    const char* DisplayTableName(DisplayTable table) { return kBindings[Index(table)]->table; }

    DisplayCheck KeepDisplaysUsable(client::WowClientDB_Display<client::CreatureDisplayInfoRec>& displays, int32_t addedDisplays,
                                    client::WowClientDB_Display<client::CreatureDisplayInfoExtraRec>& extras, int32_t addedExtras,
                                    const client::WowClientDB_Display<client::CreatureModelDataRec>& models,
                                    const client::WowClientDB_Base& races, void* const* racesById)
    {
        DisplayCheck check;
        const auto hasRace = [&](int32_t race) {
            return races.m_loaded && racesById && race >= races.m_minID && race <= races.m_maxID &&
                   racesById[race - races.m_minID] != nullptr;
        };
        // Every extra row, the client's own as the added ones: each left out is kept by id with its race's entry, for
        // the displays of it below.
        std::vector<std::pair<int32_t, size_t>> hidden;
        if (extras.m_loaded && extras.m_records)
            for (int32_t r = 0; r < extras.m_numRecords; ++r)
            {
                const client::CreatureDisplayInfoExtraRec& rec = extras.m_records[r];
                // Only the row the index answers for its id (a later row of a repeated id wins).
                if (Find(extras, rec.m_id) != &rec || hasRace(rec.m_displayRaceID))
                    continue;
                size_t at = 0;
                while (at < check.races.size() && check.races[at].race != rec.m_displayRaceID)
                    ++at;
                if (at == check.races.size())
                {
                    check.races.emplace_back();
                    check.races.back().race = rec.m_displayRaceID;
                }
                MissingRace& m = check.races[at];
                if (m.extras < MissingRace::kExamples)
                    m.examples[m.extras] = rec.m_id;
                ++m.extras;
                const bool own = r < addedExtras;
                m.ownExtras += own ? 1 : 0;
                check.ownExtrasHidden += own ? 1 : 0;
                ++check.extrasHidden;
                hidden.emplace_back(rec.m_id, at);
                Hide(extras, rec.m_id);
            }
        std::sort(hidden.begin(), hidden.end());
        const auto hiddenRace = [&](int32_t extra) -> MissingRace* {
            const auto it = std::lower_bound(hidden.begin(), hidden.end(), std::make_pair(extra, size_t{0}));
            return it != hidden.end() && it->first == extra ? &check.races[it->second] : nullptr;
        };
        // The client's own displays only when an extra row was left out: the added ones otherwise.
        if (displays.m_loaded && displays.m_records)
            for (int32_t r = hidden.empty() ? addedDisplays : 0; r < displays.m_numRecords; ++r)
            {
                client::CreatureDisplayInfoRec& rec = displays.m_records[r];
                if (Find(displays, rec.m_id) != &rec)
                    continue;
                const bool added = r >= addedDisplays;
                if (added && !Find(models, rec.m_modelID))
                {
                    Hide(displays, rec.m_id);
                    ++check.displaysHidden;
                }
                else if (!rec.m_extendedDisplayInfoID)
                    continue;
                else if (MissingRace* m = hidden.empty() ? nullptr : hiddenRace(rec.m_extendedDisplayInfoID))
                {
                    rec.m_extendedDisplayInfoID = 0;
                    ++m->displays;
                    ++check.extrasCleared;
                }
                else if (added && !Find(extras, rec.m_extendedDisplayInfoID))
                {
                    rec.m_extendedDisplayInfoID = 0;
                    ++check.extrasCleared;
                }
            }
        std::sort(check.races.begin(), check.races.end(),
                  [](const MissingRace& a, const MissingRace& b) { return a.race < b.race; });
        return check;
    }

    void CheckClientDisplays()
    {
        namespace off = wxl::offsets;
        auto* displays = reinterpret_cast<client::WowClientDB_Display<client::CreatureDisplayInfoRec>*>(off::g_creatureDisplayInfoDB);
        auto* extras = reinterpret_cast<client::WowClientDB_Display<client::CreatureDisplayInfoExtraRec>*>(
            off::g_creatureDisplayInfoExtraDB);
        auto* models = reinterpret_cast<client::WowClientDB_Display<client::CreatureModelDataRec>*>(off::g_creatureModelDataDB);
        auto* races = reinterpret_cast<client::WowClientDB_Display<client::EmotesRec>*>(off::g_chrRacesDB);
        static bool s_done = false;
        if (s_done || !displays->m_loaded || !extras->m_loaded || !models->m_loaded)
            return;
        s_done = true;
        // The rows added to each table follow the client's own (NativeTable: one table, its rows then the added).
        const Report& d = g_reports[Index(DisplayTable::CreatureDisplayInfo)];
        const Report& x = g_reports[Index(DisplayTable::CreatureDisplayInfoExtra)];
        const int32_t addedDisplays = d.outcome == Outcome::Loaded ? static_cast<int32_t>(d.stockRows) : displays->m_numRecords;
        const int32_t addedExtras = x.outcome == Outcome::Loaded ? static_cast<int32_t>(x.stockRows) : extras->m_numRecords;
        const Stopwatch watch;
        const DisplayCheck c = KeepDisplaysUsable(*displays, addedDisplays, *extras, addedExtras, *models, *races,
                                                  reinterpret_cast<void* const*>(races->m_recordsById));
        const double ms = watch.Ms();
        if (!g_displayLog)
            return;
        // One warning per race: the data names a race the client cannot draw, which is to be fixed in the data.
        for (const MissingRace& m : c.races)
        {
            char ids[96] = "";
            size_t used = 0;
            for (uint32_t i = 0; i < m.extras && i < MissingRace::kExamples && used < sizeof ids; ++i)
                used += static_cast<size_t>(std::snprintf(ids + used, sizeof ids - used, "%s%d", i ? ", " : "", m.examples[i]));
            char text[512];
            std::snprintf(text, sizeof text, "displays: race %d is not in ChrRaces: %u CreatureDisplayInfoExtra row(s) of it "
                          "left out of the index (%u of the .dbc; %s%s), %u CreatureDisplayInfo row(s) drawn without their "
                          "extra row; add race %d to chrraces.db2 (Wow.exe would read past its character variations, "
                          "0x004F3C5B)", m.race, m.extras, m.ownExtras, ids, m.extras > MissingRace::kExamples ? ", ..." : "",
                          m.displays, m.race);
            g_displayLog(true, text);
        }
        char text[400];
        std::snprintf(text, sizeof text, "displays: %u CreatureDisplayInfoExtra rows of a race ChrRaces lacks left out of the "
                      "index (%u of the .dbc), %u added CreatureDisplayInfo rows whose model CreatureModelData lacks left "
                      "out, %u whose extra row is missing or left out shown without one (checked in %.2f ms)",
                      c.extrasHidden, c.ownExtrasHidden, c.displaysHidden, c.extrasCleared, ms);
        g_displayLog(c.extrasHidden || c.displaysHidden || c.extrasCleared, text);
    }

    void SetDisplayLog(LogFn log) { g_displayLog = log; }
    void SetRetailDisplayOverrides(bool on) { g_retailDisplayOverrides = on; }
}
