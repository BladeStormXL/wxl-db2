// SPDX-License-Identifier: GPL-3.0-or-later
// The retail particle colours joined to the client's ParticleColor, the retail row winning.

#include "tables/ParticleColorTables.hpp"

#include "catalog/Catalog.hpp"
#include "catalog/gen/ParticleColor.gen.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using client::ParticleColorRec;
        using client::WowClientDB_ParticleColor;

        constexpr Bound kIdOnly[] = { { 0, Kind::Id, 0, 0, Cast::Copy } };
        const TableBinding kBinding = { "ParticleColor", "DBFilesClient\\ParticleColor.db2", 0, sizeof(ParticleColorRec), {},
                                        kIdOnly, {}, {}, 0, true };

        Report g_report;
        bool g_on = true;
        LogFn g_log = nullptr;

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        ClientTable View(void* db)
        {
            auto* d = static_cast<WowClientDB_ParticleColor*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        const ParticleColorRec* ClientRow(void* db, int32_t id)
        {
            auto* d = static_cast<WowClientDB_ParticleColor*>(db);
            if (!d->m_loaded || !d->m_recordsById || d->m_numRecords <= 0 || id < d->m_minID || id > d->m_maxID)
                return nullptr;
            return d->m_recordsById[id - d->m_minID];
        }
    }

    void SetRetailParticleColors(bool on) { g_on = on; }

    void BuildParticleColors(const Table& retail, std::vector<ParticleColorRec>& out)
    {
        out.clear();
        out.reserve(retail.Rows().size());
        const size_t start = retail.FieldIndex("Start"), mid = retail.FieldIndex("MID"), end = retail.FieldIndex("End");
        for (const wdc5::Row& r : retail.Rows())
        {
            // A row of id 0 is a record of a section under an encryption key (12.1.7: 6 rows, ids and records zero,
            // the plain decoder keeps them); 0 names no colour (ReplaceParticleColor returns on it).
            if (r.id == 0)
                continue;
            ParticleColorRec c{};
            c.m_id = static_cast<int32_t>(r.id);
            for (size_t i = 0; i < 3; ++i)
            {
                c.m_start[i] = retail.Value(r, start, i);
                c.m_mid[i] = retail.Value(r, mid, i);
                c.m_end[i] = retail.Value(r, end, i);
            }
            out.push_back(c);
        }
        std::sort(out.begin(), out.end(), [](const ParticleColorRec& a, const ParticleColorRec& b) { return a.m_id < b.m_id; });
    }

    void JoinParticleColorTable(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        g_report = Report{};
        if (!g_on)
        {
            Log(false, "particle colors: retail rows off (RetailParticleColors): the client's own ParticleColor");
            return;
        }
        if (!FileExists(kBinding.file))
        {
            Log(false, "particle colors: no ParticleColor.db2 in the archives: the client's own ParticleColor");
            return;
        }
        std::vector<ParticleColorRec> built;
        size_t unkeyed = 0;
        uint32_t shared = 0, differ = 0;
        std::string ids;
        // Memory running out while the retail rows are built ends the join: the client's own ParticleColor stays and no
        // exception leaves the load the client calls.
        try
        {
            {
                // Held only to build the records: the table is let go (freed unless another holder has it) at the brace.
                std::string error;
                const catalog::Held retail = catalog::Hold(catalog::kParticleColor, &error);
                if (!retail)
                {
                    char text[320];
                    std::snprintf(text, sizeof text, "particle colors: ParticleColor.db2 refused (%s): the client's own "
                                  "ParticleColor", error.c_str());
                    Log(true, text);
                    return;
                }
                BuildParticleColors(*retail, built);
                unkeyed = retail->Rows().size() - built.size();
            }
            if (built.empty())
            {
                Log(false, "particle colors: ParticleColor.db2 holds no row: the client's own ParticleColor");
                return;
            }

            // The client's rows a retail row replaces, and those of them whose colours differ.
            for (const ParticleColorRec& c : built)
                if (const ParticleColorRec* own = ClientRow(db, c.m_id))
                {
                    ++shared;
                    if (std::memcmp(own, &c, sizeof c) != 0 && ++differ <= 12)
                    {
                        char one[16];
                        std::snprintf(one, sizeof one, "%s%d", ids.empty() ? "" : ", ", c.m_id);
                        ids += one;
                    }
                }
        }
        catch (const std::exception&)
        {
            Log(true, "particle colors: not enough memory to build the retail rows: the client's own ParticleColor");
            return;
        }
        char text[480];
        std::snprintf(text, sizeof text, "particle colors: %zu retail rows (ids %d..%d) from ParticleColor.db2 (%zu rows of "
                      "id 0, under an encryption key, left out); %u ids the client's ParticleColor holds take the retail "
                      "row (%u with other colours%s%s%s), %zu ids added",
                      built.size(), built.front().m_id, built.back().m_id, unkeyed, shared, differ, differ ? ": " : "",
                      ids.c_str(), differ > 12 ? ", ..." : "", built.size() - shared);
        Log(false, text);

        auto* rows = static_cast<uint8_t*>(wxl::game::Native<off::SMemAllocFn>(off::SMemAlloc)(
            sizeof(ParticleColorRec) * built.size(), file, line, 0));
        if (!rows)
        {
            Log(true, "particle colors: no memory for the retail rows: the client's own ParticleColor stays");
            return;
        }
        std::memcpy(rows, built.data(), sizeof(ParticleColorRec) * built.size());
        JoinRows(kBinding, View(db), stringBytes, rows, uint32_t(built.size()), file, line, g_report);
    }

    const Report& ParticleColorTableReport() { return g_report; }

    void SetParticleColorLog(LogFn log)
    {
        g_log = log;
        SetJoinLog(log);
    }
}
