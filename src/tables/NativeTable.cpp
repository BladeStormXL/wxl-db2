// SPDX-License-Identifier: GPL-3.0-or-later
// The retail DB2 read once, its bound columns decoded into the client's records, its index and its strings.

#include "tables/NativeLoad.hpp"
#include "tables/TableTexts.hpp"
#include "tables/Sections.hpp"

#include "decode/Stopwatch.hpp"
#include "io/Db2Folder.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <string>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        namespace io = wxl::game::io;
        using wxl::game::Native;

        using namespace sections;
        using namespace native;

        LogFn g_log = nullptr;

        constexpr int32_t kIndexLine = 0x1C7;   // where the client's load allocates its index by id
        constexpr const char* kIndexFile = ".\\WowClientDB.h";

        /// The whole file in one buffer of the client's allocator, under DB2FilesClient\ first, then where `name` names it
        /// (`from` gets the path read); null when the archives hold neither.
        uint8_t* ReadFile(const char* name, size_t& size, bool& absent, std::string& from)
        {
            void* handle = nullptr;
            const auto open = [&handle](const std::string& path) {
                handle = nullptr;
                return io::FileOpen(path.c_str(), 0, &handle) && handle;
            };
            // The paths allocate: memory running out once a file is open closes it before the exception goes on.
            try
            {
                absent = !ReadDb2(name, open, &from);
            }
            catch (...)
            {
                if (handle)
                    io::FileClose(handle);
                throw;
            }
            if (absent)
                return nullptr;
            uint32_t high = 0;
            size = io::FileSize(handle, &high);
            uint8_t* bytes = size && !high ? static_cast<uint8_t*>(Alloc(size, name, 0)) : nullptr;
            uint32_t got = 0;
            if (bytes && (!io::FileRead(handle, bytes, static_cast<uint32_t>(size), &got) || got != size))
            {
                Free(bytes);
                bytes = nullptr;
            }
            io::FileClose(handle);
            return bytes;
        }
    }

    namespace native
    {
        void* Alloc(size_t bytes, const char* file, int32_t line)
        {
            return Native<off::SMemAllocFn>(off::SMemAlloc)(bytes, file, line, 0);
        }

        void Free(void* p)
        {
            if (p)
                Native<off::SMemFreeFn>(off::SMemFree)(p, nullptr, 0, 0);
        }
    }

    void SetLog(LogFn log)
    {
        g_log = log;
    }

    bool FileExists(const char* name)
    {
        const auto open = [](const char* path) {
            void* handle = nullptr;
            if (!io::FileOpen(path, 0, &handle) || !handle)
                return false;
            io::FileClose(handle);
            return true;
        };
        // A name with no DB2FilesClient\ path (the client's .dbc a load checks) is looked for where it names, nothing
        // allocated. A .db2's paths allocate before any file is opened: memory running out looks only where it names.
        try
        {
            if (Db2FolderPath(name).empty())
                return open(name);
            return ReadDb2(name, [&open](const std::string& path) { return open(path.c_str()); });
        }
        catch (const std::exception&)
        {
            return open(name);
        }
    }

    namespace
    {
        Outcome Load(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                     Report& report, const Stock& stock);
    }

    Outcome LoadNative(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                       Report& report)
    {
        return Load(binding, table, file, line, report, Stock{});
    }

    Outcome AddNative(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, const char* file,
                      int32_t line, Report& report)
    {
        Stock stock;
        if (*table.loaded && *table.numRecords > 0)
        {
            stock.rows = static_cast<uint32_t>(*table.numRecords);
            stock.stringBytes = stringBytes;
            stock.minID = *table.minID, stock.maxID = *table.maxID;
            stock.records = static_cast<uint8_t*>(*table.records);
            stock.byId = *table.recordsById;
            stock.strings = *table.strings;
        }
        return Load(binding, table, file, line, report, stock);
    }

    namespace
    {
        Outcome Load(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                     Report& report, const Stock& stock)
        {
            report = Report{};
            size_t size = 0;
            bool absent = false;
            Stopwatch watch;
            std::string from;   // the file read, the one the lines name; empty when the read stopped before it
            uint8_t* bytes = nullptr;
            // Memory running out on the paths of the read fails it as an unreadable file: no exception leaves the load.
            try
            {
                bytes = ReadFile(binding.file, size, absent, from);
            }
            catch (const std::exception&)
            {
                absent = false;
            }
            report.readMs = watch.Lap();
            if (absent)
                return report.outcome = Outcome::NoFile;
            report.outcome = Outcome::Refused;
            report.fileBytes = size;
            LoadState state{binding, table, file, line, report, stock, bytes, size};
            const char* const stringsBefore = *table.strings;
            const auto decode = [&] {
                // FileDataID columns' paths, until the strings are packed. In here: a deque allocates when made.
                std::deque<std::string> texts;
                if (!bytes)
                    return Fail(report, "the file cannot be read whole");
                Built built;
                if (!BuildRows(state, texts, built))
                    return false;
                return !built.rows || JoinStock(state, built);
            };
            // Memory running out in the decoding refuses the file as a damaged one: no exception leaves the load, which
            // the client calls. Nothing of the client's table has changed where the decoding can throw.
            bool ok = false;
            try
            {
                ok = decode();
            }
            catch (const std::exception&)
            {
                Fail(report, "not enough memory to decode it");
            }
            report.decodeMs = watch.Lap();

            if (!ok)
            {
                Free(state.records);
                Free(bytes);
                if (g_log)
                {
                    char text[256];
                    std::snprintf(text, sizeof text, "%s: %s left to the client's own table: %s", binding.table,
                                  from.empty() ? binding.file : from.c_str(), report.why);
                    g_log(true, text);
                }
                return report.outcome = Outcome::Refused;
            }
            // Nothing to add: the client's own table stays as it loaded it.
            if (stock.rows && !report.addedRows)
            {
                Free(state.records);
                Free(bytes);
                report.rows = report.stockRows = stock.rows;
                report.recordBytes = size_t(binding.recordSize) * stock.rows;
                report.byIdBytes = sizeof(void*) * size_t(stock.maxID - stock.minID + 1);
                report.stringBytes = stock.stringBytes;
                report.peakBytes = stock.Kept(binding.recordSize) + report.fileBytes + size_t(binding.recordSize) *
                                   (report.shadowedRows);
                if (g_log)
                {
                    char text[256];
                    std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept, none added from %s (%u of its "
                                  "rows hold ids the file has); read in %.2f ms, decoded in %.2f ms", binding.table, stock.rows,
                                  from.c_str(), report.shadowedRows, report.readMs, report.decodeMs);
                    g_log(false, text);
                }
                return report.outcome = Outcome::Loaded;
            }
            // An empty table stays unloaded, as the client leaves one.
            const uint32_t rows = report.rows;
            *table.numRecords = static_cast<int32_t>(rows);
            if (rows)
            {
                // The index by id, built as the client builds it.
                *table.maxID = 0;
                *table.minID = 0xFFFFFFF;
                const auto idOf = [&](uint32_t r) {
                    int32_t id;
                    std::memcpy(&id, state.records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                    return id;
                };
                for (uint32_t r = 0; r < rows; ++r)
                {
                    *table.maxID = idOf(r) > *table.maxID ? idOf(r) : *table.maxID;
                    *table.minID = idOf(r) < *table.minID ? idOf(r) : *table.minID;
                }
                // The span was checked before anything of the client's table changed. The client's allocator ends the
                // game rather than return null; a stand-in that does leaves the table empty.
                const size_t slots = IndexSlots(*table.minID, *table.maxID);
                void** byId = slots ? static_cast<void**>(Alloc(slots * sizeof(void*), kIndexFile, kIndexLine)) : nullptr;
                if (!byId)
                {
                    Free(state.records);
                    Free(bytes);
                    if (*table.strings != stringsBefore)
                        Free(const_cast<char*>(*table.strings));
                    *table.strings = nullptr;
                    *table.records = nullptr;
                    *table.recordsById = nullptr;
                    *table.numRecords = 0;
                    *table.maxID = 0;
                    *table.minID = 0xFFFFFFF;
                    *table.loaded = 0;
                    Fail(report, "no memory for the index by id: the table is left empty");
                    if (g_log)
                    {
                        char text[256];
                        std::snprintf(text, sizeof text, "%s: %s: %s", binding.table, from.c_str(), report.why);
                        g_log(true, text);
                    }
                    return report.outcome = Outcome::Refused;
                }
                std::memset(byId, 0, slots * sizeof(void*));
                for (uint32_t r = 0; r < rows; ++r)
                    byId[idOf(r) - *table.minID] = state.records + size_t(r) * binding.recordSize;
                *table.records = state.records;
                *table.recordsById = byId;
                *table.loaded = 1;
                report.recordBytes = size_t(binding.recordSize) * rows;
                report.byIdBytes = slots * sizeof(void*);
            }
            // The file and the table at once; joining, the client's first table and the decoded rows beside them.
            report.peakBytes = std::max(report.peakBytes, report.fileBytes + report.recordBytes + report.byIdBytes +
                                                              report.stringBytes);
            Free(bytes);
            if (g_log)
            {
                char text[640];
                int n = report.replacedRows
                    ? std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept (%u replaced), %u retail rows "
                                    "from %s (%u copies, %u encrypted sections, %u rows under a key left out); kept %zu bytes",
                                    binding.table, report.stockRows, report.replacedRows, report.addedRows, from.c_str(),
                                    report.copies, report.encryptedSections, report.encryptedSkipped,
                                    report.recordBytes + report.byIdBytes + report.stringBytes)
                    : std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept, %u added from %s (%u of "
                                    "its rows hold ids the file has; %u copies, %u encrypted sections, %u rows under a key "
                                    "left out); kept %zu bytes", binding.table, report.stockRows, report.addedRows,
                                    from.c_str(), report.shadowedRows, report.copies, report.encryptedSections,
                                    report.encryptedSkipped, report.recordBytes + report.byIdBytes + report.stringBytes);
                for (size_t u = 0; u < binding.untranslated.size() && u < 8 && n > 0 && size_t(n) < sizeof text; ++u)
                    n += std::snprintf(text + n, sizeof text - n, "%s %s not carried in %u rows", u ? "," : ";",
                                       binding.untranslated[u].column, report.untranslated[u]);
                if (!binding.files.empty() && n > 0 && size_t(n) < sizeof text)
                    n += std::snprintf(text + n, sizeof text - n, "; %u file ids no listfile names yet", report.unnamed);
                if (n > 0 && size_t(n) < sizeof text)
                    n += std::snprintf(text + n, sizeof text - n, "; read in %.2f ms, decoded and joined in %.2f ms",
                                       report.readMs, report.decodeMs);
                g_log(false, text);
            }
            return report.outcome = Outcome::Loaded;
        }
    }
}
