// SPDX-License-Identifier: GPL-3.0-or-later
// The display check on tables made here (no client, no file): every CreatureDisplayInfoExtra row of a race ChrRaces
// lacks leaves the index, the client's own as the added ones, each race reported with its rows' count and first ids;
// the displays of those rows keep none; the client's other rows are left as they are; and the check's cost on tables of
// the client's size.

#include "Check.hpp"
#include "decode/Stopwatch.hpp"
#include "tables/DisplayTables.hpp"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using client::CreatureDisplayInfoExtraRec;
    using client::CreatureDisplayInfoRec;
    using client::CreatureModelDataRec;
    using tables::DisplayCheck;
    using tables::MissingRace;
    using test::Check;

    /// A WowClientDB<T> over rows held here, indexed by id as the client indexes its own.
    template <class R>
    struct Table
    {
        std::vector<R> rows;
        std::vector<R*> byId;
        client::WowClientDB_Display<R> db{};

        void Index()
        {
            int32_t lo = INT32_MAX, hi = INT32_MIN;
            for (const R& r : rows)
            {
                lo = r.m_id < lo ? r.m_id : lo;
                hi = r.m_id > hi ? r.m_id : hi;
            }
            byId.assign(rows.empty() ? 0 : static_cast<size_t>(hi - lo + 1), nullptr);
            for (R& r : rows)
                byId[static_cast<size_t>(r.m_id - lo)] = &r;
            db.m_loaded = 1;
            db.m_numRecords = static_cast<int32_t>(rows.size());
            db.m_minID = lo;
            db.m_maxID = hi;
            db.m_records = rows.data();
            db.m_recordsById = byId.data();
        }

        const R* Find(int32_t id) const
        {
            return id >= db.m_minID && id <= db.m_maxID ? db.m_recordsById[id - db.m_minID] : nullptr;
        }
    };

    /// ChrRaces as its index: a row for each race given.
    struct Races
    {
        client::WowClientDB_Base db{};
        std::vector<void*> byId;
        int32_t row = 0;

        explicit Races(std::initializer_list<int32_t> ids)
        {
            int32_t hi = 0;
            for (int32_t id : ids)
                hi = id > hi ? id : hi;
            byId.assign(static_cast<size_t>(hi), nullptr);
            for (int32_t id : ids)
                byId[static_cast<size_t>(id - 1)] = &row;
            db.m_loaded = 1;
            db.m_numRecords = static_cast<int32_t>(ids.size());
            db.m_minID = 1;
            db.m_maxID = hi;
        }
    };

    CreatureDisplayInfoExtraRec Extra(int32_t id, int32_t race)
    {
        CreatureDisplayInfoExtraRec r{};
        r.m_id = id;
        r.m_displayRaceID = race;
        return r;
    }

    CreatureDisplayInfoRec Display(int32_t id, int32_t model, int32_t extra)
    {
        CreatureDisplayInfoRec r{};
        r.m_id = id;
        r.m_modelID = model;
        r.m_extendedDisplayInfoID = extra;
        return r;
    }

    CreatureModelDataRec Model(int32_t id)
    {
        CreatureModelDataRec r{};
        r.m_id = id;
        return r;
    }

    DisplayCheck Run(Table<CreatureDisplayInfoRec>& d, int32_t addedDisplays, Table<CreatureDisplayInfoExtraRec>& x,
                     int32_t addedExtras, const Table<CreatureModelDataRec>& m, const Races& r)
    {
        return tables::KeepDisplaysUsable(d.db, addedDisplays, x.db, addedExtras, m.db, r.db,
                                          reinterpret_cast<void* const*>(r.byId.data()));
    }

    // The Temple of the Jade Serpent's case: the .dbc's extra rows of the Pandarens' 24 with no ChrRaces row for it,
    // a race inside ChrRaces' range with no row (9), and an added row of the Kul Tirans' 32.
    void MissingRaces()
    {
        Races races{1, 2, 3, 4, 5, 6, 7, 8, 10, 11};
        Table<CreatureDisplayInfoExtraRec> extras;
        extras.rows = {Extra(10, 1), Extra(11, 24), Extra(12, 24), Extra(13, 9), Extra(14, 24), Extra(15, 24),
                       Extra(16, 24), Extra(17, 24), Extra(18, 24), Extra(100, 32), Extra(101, 2)};
        extras.Index();
        Table<CreatureModelDataRec> models;
        models.rows = {Model(1), Model(2)};
        models.Index();
        Table<CreatureDisplayInfoRec> displays;
        displays.rows = {Display(1, 1, 11), Display(2, 1, 10), Display(3, 1, 999), Display(4, 2, 18), Display(5, 1, 0),
                         Display(50, 7, 0), Display(51, 1, 100), Display(52, 1, 998), Display(53, 1, 101)};
        displays.Index();

        const DisplayCheck c = Run(displays, 5, extras, 9, models, races);
        Check(c.extrasHidden == 9 && c.ownExtrasHidden == 8, "every extra row of a race ChrRaces lacks leaves the index, "
                                                              "the .dbc's 8 and the added one");
        Check(c.races.size() == 3 && c.races[0].race == 9 && c.races[1].race == 24 && c.races[2].race == 32,
              "one entry per race ChrRaces lacks, by id: 9 (in its range, no row), 24, 32");
        if (c.races.size() == 3)
        {
            const MissingRace& p = c.races[1];
            std::printf("     race 24: %u rows (%u of the .dbc), %u displays, first %d %d %d %d %d\n", p.extras, p.ownExtras,
                        p.displays, p.examples[0], p.examples[1], p.examples[2], p.examples[3], p.examples[4]);
            Check(p.extras == 7 && p.ownExtras == 7 && p.displays == 2, "race 24: 7 rows of the .dbc, 2 displays of them");
            Check(p.examples[0] == 11 && p.examples[1] == 12 && p.examples[2] == 14 && p.examples[3] == 15 &&
                      p.examples[4] == 16, "race 24: its first 5 extra ids, in the table's order");
            Check(c.races[0].extras == 1 && c.races[0].ownExtras == 1 && c.races[0].examples[0] == 13 &&
                      c.races[0].displays == 0, "race 9: its one row of the .dbc, no display of it");
            Check(c.races[2].extras == 1 && c.races[2].ownExtras == 0 && c.races[2].examples[0] == 100 &&
                      c.races[2].displays == 1, "race 32: its added row and the added display of it");
        }
        Check(!extras.Find(11) && !extras.Find(18) && !extras.Find(13) && !extras.Find(100) && extras.Find(10) &&
                  extras.Find(101), "the rows of races 9, 24 and 32 leave the index, those of races 1 and 2 stay");
        Check(extras.rows[1].m_displayRaceID == 24, "a row left out keeps its values");
        Check(displays.Find(1)->m_extendedDisplayInfoID == 0 && displays.Find(4)->m_extendedDisplayInfoID == 0,
              "the .dbc's displays of a row left out keep no extra row");
        Check(displays.Find(2)->m_extendedDisplayInfoID == 10 && displays.Find(3)->m_extendedDisplayInfoID == 999,
              "the .dbc's other displays are left as they are, a missing extra row included");
        Check(!displays.Find(50) && displays.Find(51)->m_extendedDisplayInfoID == 0 &&
                  displays.Find(52)->m_extendedDisplayInfoID == 0 && displays.Find(53)->m_extendedDisplayInfoID == 101,
              "added displays: no model leaves the index, a row left out or missing kept as none, a usable one kept");
        Check(c.displaysHidden == 1 && c.extrasCleared == 4, "1 added display left out, 4 displays without their extra row");
    }

    // Every race in ChrRaces: nothing changes, and the client's own displays are not even read.
    void NoMissingRace()
    {
        Races races{1, 2};
        Table<CreatureDisplayInfoExtraRec> extras;
        extras.rows = {Extra(10, 1), Extra(11, 2)};
        extras.Index();
        Table<CreatureModelDataRec> models;
        models.rows = {Model(1)};
        models.Index();
        Table<CreatureDisplayInfoRec> displays;
        displays.rows = {Display(1, 1, 11), Display(2, 5, 997), Display(3, 1, 10)};
        displays.Index();
        const DisplayCheck c = Run(displays, 3, extras, 2, models, races);
        Check(c.races.empty() && c.extrasHidden == 0 && c.extrasCleared == 0 && c.displaysHidden == 0 && extras.Find(10) &&
                  extras.Find(11) && displays.Find(2) && displays.Find(2)->m_extendedDisplayInfoID == 997,
              "every race in ChrRaces: the tables stay as the client loaded them");
    }

    // The cost on tables of the client's size: about 21,000 extra rows and 32,000 displays of its .dbc, 120,000 added
    // displays; once with every race known, once with a race of 21 rows missing (the .dbc's displays read too).
    void Cost()
    {
        Races races{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21};
        for (const bool missing : {false, true})
        {
            Table<CreatureDisplayInfoExtraRec> extras;
            for (int32_t i = 0; i < 21000; ++i)
                extras.rows.push_back(Extra(1 + i, missing && i % 1000 == 0 ? 24 : 1 + i % 21));
            extras.Index();
            Table<CreatureModelDataRec> models;
            for (int32_t i = 0; i < 4000; ++i)
                models.rows.push_back(Model(1 + i));
            models.Index();
            Table<CreatureDisplayInfoRec> displays;
            for (int32_t i = 0; i < 152000; ++i)
                displays.rows.push_back(Display(1 + i, 1 + i % 4000, i % 3 ? 1 + i % 21000 : 0));
            displays.Index();
            const Stopwatch watch;
            const DisplayCheck c = Run(displays, 32000, extras, 21000, models, races);
            const double ms = watch.Ms();
            std::printf("     %s: %u extra rows left out, %u displays without one, checked in %.2f ms\n",
                        missing ? "race 24 missing" : "every race known", c.extrasHidden, c.extrasCleared, ms);
            Check(c.extrasHidden == (missing ? 21u : 0u) && (c.races.size() == (missing ? 1u : 0u)),
                  missing ? "client size, race 24 missing: its 21 rows left out" : "client size, every race known: none");
            Check(ms < 50.0, "the check costs under 50 ms on tables of the client's size");
        }
    }
}

int main()
{
    MissingRaces();
    NoMissingRace();
    Cost();
    return test::Result();
}
