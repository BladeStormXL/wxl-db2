// SPDX-License-Identifier: GPL-3.0-or-later
// The replaced table loads on a truncated or damaged DB2, on the stock image: the file is refused with a line naming
// it and the reason, the client's own table stays as Wow.exe loads it, nothing is asked of the client's allocator
// that it could not give (it exits on a failed allocation: SMem_ReportAllocationFailure 0x0076E4E0), and no
// exception leaves the load, memory running out included. Memory running out at each allocation of the particle
// colour join in turn: the join goes through, or ends with one warning line and the client's own ParticleColor as
// Wow.exe loads it; no exception leaves it.

#include "LiquidFixture.hpp"

#include "Faults.hpp"
#include "Wdc5Writer.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/gen/ParticleColor.gen.hpp"
#include "tables/LiquidTables.hpp"
#include "tables/NativeTable.hpp"
#include "tables/ParticleColorTables.hpp"
#include "tables/gen/LiquidMaterialBinding.gen.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace
{
    // One allocation of this program's own code made to fail: the (g_failAfter + 1)th from now, -1 for none. The
    // stand-ins for the client's file layer and allocator are exempt (the client's code throws nothing).
    long g_failAfter = -1;
    int g_exempt = 0;
    size_t g_failed = 0;

    struct Exempt
    {
        Exempt() { ++g_exempt; }
        ~Exempt() { --g_exempt; }
    };
}

void* operator new(size_t bytes)
{
    if (g_failAfter >= 0 && !g_exempt && g_failAfter-- == 0)
    {
        ++g_failed;
        throw std::bad_alloc();
    }
    if (void* p = std::malloc(bytes ? bytes : 1))
        return p;
    throw std::bad_alloc();
}

void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

namespace test
{
    template <>
    inline bool IsString<wxl_db2::client::ParticleColorRec>(size_t) { return false; }
}

namespace
{
    using namespace test;
    namespace bindings = wxl_db2::bindings;
    namespace catalog = wxl_db2::catalog;
    namespace tables = wxl_db2::tables;

    constexpr const char* kMaterialDbc = "dbfilesclient\\liquidmaterial.dbc";
    constexpr const char* kMaterialDb2 = "dbfilesclient\\liquidmaterial.db2";

    // The header's and the first section header's fields a case rewrites (decode/Wdc5Format.hpp).
    constexpr size_t kRecordCount = 136, kRecordSize = 144, kIdIndex = 174, kHeaderEnd = 204;
    constexpr size_t kSectionOffset = kHeaderEnd + 8, kSectionRecords = kHeaderEnd + 12, kSectionIdList = kHeaderEnd + 24;

    int32_t __stdcall StandOpenEx(void* archive, const char* name, uint32_t flags, void** result)
    {
        const Exempt hold;
        return files::OpenEx(archive, name, flags, result);
    }
    int32_t __stdcall StandReadFile(void* file, void* buffer, uint32_t count, uint32_t* read, void* overlapped, uint32_t unknown)
    {
        const Exempt hold;
        return files::ReadFile(file, buffer, count, read, overlapped, unknown);
    }
    int32_t __stdcall StandCloseFile(void* file)
    {
        const Exempt hold;
        return files::CloseFile(file);
    }
    void* __stdcall StandAlloc(size_t bytes, const char* file, int32_t line, uint32_t flags)
    {
        const Exempt hold;
        return files::Alloc(bytes, file, line, flags);
    }
    int32_t __stdcall StandFree(void* p, const char* file, int32_t line, uint32_t flags)
    {
        const Exempt hold;
        return files::Free(p, file, line, flags);
    }

    std::string g_line;      // the last line a load wrote
    bool g_warning = false;
    size_t g_warnings = 0;   // the warning lines written since the count was cleared
    void Log(bool warning, const char* text)
    {
        const Exempt hold;
        g_warning = warning;
        g_warnings += warning;
        g_line = text;
    }

    void Set32(std::vector<uint8_t>& bytes, size_t at, uint32_t value) { std::memcpy(bytes.data() + at, &value, 4); }
    void Set16(std::vector<uint8_t>& bytes, size_t at, uint16_t value) { std::memcpy(bytes.data() + at, &value, 2); }

    /// A .dbc in the client's layout: `columns` 32-bit values a row.
    std::vector<uint8_t> Dbc(uint32_t columns, const std::vector<std::vector<uint32_t>>& rows)
    {
        std::vector<uint8_t> out(20);
        for (const auto& row : rows)
            for (uint32_t c = 0; c < columns; ++c)
            {
                const uint32_t v = c < row.size() ? row[c] : 0;
                out.insert(out.end(), reinterpret_cast<const uint8_t*>(&v), reinterpret_cast<const uint8_t*>(&v) + 4);
            }
        const uint32_t head[5] = {0x43424457, uint32_t(rows.size()), columns, columns * 4, 1};
        std::memcpy(out.data(), head, sizeof head);
        out.push_back(0);
        return out;
    }

    const std::vector<uint8_t>& StockDbc()
    {
        static const std::vector<uint8_t> dbc = Dbc(3, {{1, 0, 1}, {2, 1, 0}, {3, 0, 1}});
        return dbc;
    }

    /// LiquidMaterial.db2 of these ids (Flags = the id's low byte, LVF 2), one section, the ids in its id list.
    std::vector<uint8_t> Material(const std::vector<uint32_t>& ids)
    {
        test::wdc5w::Section s;
        for (uint32_t id : ids)
            s.rows.push_back(test::wdc5w::Row{id, {id & 0xFF, 2}, {}});
        return test::wdc5w::Write(bindings::kLiquidMaterial.layout, {1, 1}, {32, 8}, {s});
    }

    /// The file the other tests load: a plain section with a copy, a keyed one without its key, a keyed readable one.
    std::vector<uint8_t> Sections()
    {
        using test::wdc5w::Row;
        test::wdc5w::Section plain, keyed, decrypted;
        plain.rows = {Row{3, {1, 0xFF}, {}}, Row{1, {0, 2}, {}}};
        plain.copies = {{7, 3}};
        keyed.rows = {Row{9, {5, 5}, {}}};
        keyed.key = 0x1234, keyed.zeroed = true;
        decrypted.rows = {Row{12, {3, 3}, {}}};
        decrypted.key = 0x5678;
        return test::wdc5w::Write(bindings::kLiquidMaterial.layout, {1, 1}, {32, 8}, {plain, keyed, decrypted});
    }

    struct Loaded
    {
        Ran ran;
        tables::Outcome outcome = tables::Outcome::NoFile;
        std::string why;
        bool asked = false;      // an allocation the client's allocator would have refused
        bool tableKept = false;  // the client's table as before the load, nothing leaked
        bool named = false;      // a warning line naming the file and the reason
        int32_t rows = 0, minID = 0, maxID = 0;
        size_t byIdBytes = 0;
    };

    void Describe(const char* what, const Loaded& l)
    {
        std::printf("     %s: %s%s%s%s\n", what, l.ran.Clean() ? (l.outcome == tables::Outcome::Refused ? "refused: " : "loaded") : l.ran.Text().c_str(),
                    l.ran.Clean() && l.outcome == tables::Outcome::Refused ? l.why.c_str() : "",
                    l.asked ? "; an allocation the client could not give was asked (it exits there)" : "",
                    l.ran.Clean() && l.outcome == tables::Outcome::Refused && !l.named ? "; no line names the file and the reason" : "");
    }

    void Fill(Loaded& l, const MaterialTable& t, size_t refusedBefore)
    {
        const auto& r = tables::LiquidMaterialReport();
        l.outcome = r.outcome;
        l.why = r.why;
        l.byIdBytes = r.byIdBytes;
        l.asked = files::g_refused != refusedBefore;
        l.named = g_warning && g_line.find(bindings::kLiquidMaterial.file) != std::string::npos && !l.why.empty() &&
                  g_line.find(l.why) != std::string::npos;
        l.rows = t.db.m_numRecords, l.minID = t.db.m_minID, l.maxID = t.db.m_maxID;
    }

    /// The DB2 alone in the archives, loaded into an empty table (tables::LoadNative). A load that was stopped
    /// leaves its table to the process: its state is not known.
    Loaded Alone(const std::vector<uint8_t>& db2, MaterialTable** keep = nullptr)
    {
        files::g_files.clear();
        files::g_files[kMaterialDb2] = db2;
        g_line.clear(), g_warning = false;
        Loaded l;
        MaterialTable* t = NewMaterial();
        const size_t before = files::g_live, refused = files::g_refused;
        l.ran = Run([&] { tables::LoadLiquidMaterial(&t->db, "test", 1); });
        if (!l.ran.Clean())
            return l;
        Fill(l, *t, refused);
        l.tableKept = !t->db.m_loaded && !t->db.m_numRecords && files::g_live == before;
        if (keep)
            *keep = t;
        else
            delete t;
        return l;
    }

    /// The client's own .dbc (ids 1, 2, 3) and the DB2, through the wrapped load, beside Wow.exe's load of the .dbc.
    Loaded Union(const std::vector<uint8_t>& db2, long failAfter = -1)
    {
        files::g_files.clear();
        files::g_files[kMaterialDbc] = StockDbc();
        std::unique_ptr<MaterialTable> wow(NewMaterial());
        WowLoad(*wow);
        files::g_files[kMaterialDb2] = db2;
        g_line.clear(), g_warning = false;
        Loaded l;
        MaterialTable* t = NewMaterial();
        const size_t before = files::g_live, refused = files::g_refused;
        g_failAfter = failAfter;
        l.ran = Run([&] { NativeLoad(*t); });
        g_failAfter = -1;
        if (l.ran.faulted)
            return l;
        Fill(l, *t, refused);
        std::string why;
        l.tableKept = Same(*wow, *t, DbcStrings(StockDbc()), why) && files::g_live - before == t->Kept(DbcStrings(StockDbc()));
        delete t;
        return l;
    }

    bool RefusedWhole(const Loaded& l)
    {
        return l.ran.Clean() && l.outcome == tables::Outcome::Refused && !l.asked && l.tableKept && l.named;
    }

    void Valid()
    {
        const Loaded alone = Alone(Sections());
        Check(alone.ran.Clean() && alone.outcome == tables::Outcome::Loaded && alone.rows == 4 && alone.minID == 1 && alone.maxID == 12 &&
                  alone.byIdBytes == 12 * sizeof(void*) && !alone.asked,
              "a valid file alone: 3 rows and a copy, the index over ids 1-12");
        const Loaded both = Union(Sections());
        Check(both.ran.Clean() && both.outcome == tables::Outcome::Loaded && both.rows == 5 && both.minID == 1 && both.maxID == 12 &&
                  !both.asked,
              "a valid file beside the client's .dbc: its 3 rows and the 2 added");
    }

    /// A section whose record count times the record size passes 32 bits: 65 537 records of 65 536 bytes, 64 KiB there.
    void RecordBytesOverflow()
    {
        std::vector<uint8_t> file = Material({1});
        uint32_t data = 0;
        std::memcpy(&data, file.data() + kSectionOffset, 4);
        file.resize(data);
        const uint32_t records = 0x10001, recordSize = 0x10000;
        Set32(file, kRecordCount, records);
        Set32(file, kRecordSize, recordSize);
        Set32(file, kSectionRecords, records);
        Set32(file, kSectionIdList, records * 4);
        file.resize(file.size() + recordSize, 0);
        for (uint32_t id = 1; id <= records; ++id)
            file.insert(file.end(), reinterpret_cast<const uint8_t*>(&id), reinterpret_cast<const uint8_t*>(&id) + 4);
        const Loaded alone = Alone(file);
        Check(RefusedWhole(alone), "records whose byte count overflows 32 bits: refused (the file alone)");
        Describe("65 537 records of 65 536 bytes in a 328 KiB file, alone", alone);
        const Loaded both = Union(file);
        Check(RefusedWhole(both), "records whose byte count overflows 32 bits: refused, the client's .dbc as Wow.exe loads it");
        Describe("the same beside the .dbc", both);
    }

    /// No id list and an id column past the file's fields.
    void IdColumn()
    {
        std::vector<uint8_t> file = Material({1});
        Set32(file, kSectionIdList, 0);
        Set16(file, kIdIndex, 0xFFFF);
        const Loaded l = Union(file);
        Check(RefusedWhole(l), "an id column that is not one of the file's fields: refused");
        Describe("idIndex 65 535 of 2 fields, no id list", l);
    }

    /// Ids whose index by id (a pointer for each id from the lowest to the highest) no allocator gives.
    void IdSpan()
    {
        struct Case
        {
            const char* what;
            std::vector<uint32_t> ids;
        };
        const Case cases[] = {
            {"ids 1 and 2 147 483 647 (an 8 GiB index)", {1, 0x7FFFFFFFu}},
            {"ids 1 and 1 073 741 825 (its size wraps to 4 bytes)", {1, 0x40000001u}},
            {"ids -2 147 483 647 and 2 147 483 647 (the span overflows)", {0x80000001u, 0x7FFFFFFFu}},
            {"ids 1 and 16 777 217 (one past the index's limit)", {1, (1u << 24) + 1}},
        };
        for (const Case& c : cases)
        {
            const Loaded alone = Alone(Material(c.ids));
            Check(RefusedWhole(alone), (std::string(c.what) + ": refused (the file alone)").c_str());
            Describe("alone", alone);
            const Loaded both = Union(Material(c.ids));
            Check(RefusedWhole(both), (std::string(c.what) + ": refused, the client's .dbc as Wow.exe loads it").c_str());
            Describe("beside the .dbc", both);
        }
        MaterialTable* t = nullptr;
        const Loaded edge = Alone(Material({1, 1u << 24}), &t);
        const bool indexed = t && t->db.m_loaded && t->db.m_recordsById && t->db.m_recordsById[0] == &t->db.m_records[0] &&
                             t->db.m_recordsById[(1 << 24) - 1] == &t->db.m_records[1];
        Check(edge.ran.Clean() && edge.outcome == tables::Outcome::Loaded && edge.minID == 1 && edge.maxID == (1 << 24) &&
                  edge.byIdBytes == (size_t(1) << 24) * sizeof(void*) && indexed && !edge.asked,
              "ids 1 and 16 777 216 (the limit: a 64 MiB index): loaded, both rows found");
        delete t;
    }

    /// A negative id is no fault: the index starts below zero, as the client's own load would build it.
    void NegativeId()
    {
        MaterialTable* t = nullptr;
        const Loaded l = Alone(Material({0xFFFFFFFBu, 3}), &t);
        const bool indexed = t && t->db.m_loaded && t->db.m_recordsById && t->db.m_recordsById[0] == &t->db.m_records[0] &&
                             t->db.m_recordsById[8] == &t->db.m_records[1];
        Check(l.ran.Clean() && l.outcome == tables::Outcome::Loaded && l.minID == -5 && l.maxID == 3 &&
                  l.byIdBytes == 9 * sizeof(void*) && indexed && !l.asked,
              "ids -5 and 3: loaded, the index over -5..3 (no fault: as the client's own load builds it)");
        delete t;
    }

    /// Rows built from other tables joined to the client's (tables::JoinRows): the same index, the same limit.
    void Joined()
    {
        const auto join = [](std::initializer_list<int32_t> ids, const char* what) {
            files::g_files.clear();
            g_line.clear(), g_warning = false;
            std::unique_ptr<MaterialTable> t(NewMaterial());
            const size_t before = files::g_live, refused = files::g_refused;
            const uint32_t size = bindings::kLiquidMaterial.recordSize;
            auto* records = static_cast<uint8_t*>(files::Alloc(size * ids.size(), nullptr, 0, 0));
            std::memset(records, 0, size * ids.size());
            uint32_t r = 0;
            for (int32_t id : ids)
                std::memcpy(records + size * r++, &id, 4);
            const tables::ClientTable view = {&t->db.m_loaded, &t->db.m_numRecords, &t->db.m_maxID, &t->db.m_minID, &t->db.m_strings,
                                              reinterpret_cast<void**>(&t->db.m_records), reinterpret_cast<void***>(&t->db.m_recordsById)};
            tables::Report report;
            tables::Outcome outcome = tables::Outcome::NoFile;
            const Ran ran = Run([&] {
                outcome = tables::JoinRows(bindings::kLiquidMaterial, view, 0, records, uint32_t(ids.size()), "test", 1, report);
            });
            const bool asked = files::g_refused != refused;
            const bool kept = ran.Clean() && !t->db.m_loaded && !t->db.m_numRecords && files::g_live == before;
            Check(ran.Clean() && outcome == tables::Outcome::Refused && !asked && kept && g_warning && report.why[0],
                  (std::string("joined rows of ") + what + ": refused, the table as it was").c_str());
            std::printf("     %s%s%s\n", ran.Clean() ? (outcome == tables::Outcome::Refused ? "refused: " : "joined") : ran.Text().c_str(),
                        ran.Clean() && outcome == tables::Outcome::Refused ? report.why : "",
                        asked ? "; an allocation the client could not give was asked (it exits there)" : "");
            if (!ran.Clean())
                t.release();
        };
        join({1, 0x7FFFFFFF}, "ids 1 and 2 147 483 647");
        join({1, 0x40000001}, "ids 1 and 1 073 741 825");
    }

    /// Every shorter file beside the client's .dbc.
    void Truncated()
    {
        const std::vector<uint8_t> whole = Sections();
        size_t stopped = 0, kept = 0, unnamed = 0;
        std::string first;
        for (size_t size = 0; size < whole.size(); ++size)
        {
            const Loaded l = Union(std::vector<uint8_t>(whole.begin(), whole.begin() + size));
            kept += RefusedWhole(l);
            unnamed += l.ran.Clean() && l.outcome == tables::Outcome::Refused && !l.named;
            if (!l.ran.Clean() && !stopped++)
                first = "cut at " + std::to_string(size) + ": " + l.ran.Text();
        }
        Check(kept == whole.size(), "every shorter file: refused with its line, the client's .dbc as Wow.exe loads it, nothing kept");
        std::printf("     %zu lengths: %zu refused whole, %zu stopped the load, %zu without a line naming the file%s%s\n", whole.size(),
                    kept, stopped, unnamed, first.empty() ? "" : "; ", first.c_str());
    }

    /// Each 32-bit field of the header, the section headers and the field metadata set to values no file holds.
    void Damaged()
    {
        const std::vector<uint8_t> whole = Sections();
        uint32_t data = 0;
        std::memcpy(&data, whole.data() + kSectionOffset, 4);
        size_t cases = 0, stopped = 0, asked = 0, wrong = 0, loaded = 0;
        for (size_t at = kRecordCount; at + 4 <= data; at += 4)
            for (uint32_t value : {0xFFFFFFFFu, 0xFFFFFFF0u, 0x80000000u, 0x7FFFFFFFu, 0x40000001u, 0x10000000u, 0x10001u, 0u})
            {
                auto bad = whole;
                Set32(bad, at, value);
                const Loaded l = Union(bad);
                ++cases;
                asked += l.asked;
                loaded += l.ran.Clean() && l.outcome == tables::Outcome::Loaded;
                // Refused: the client's table as it was. Loaded (bytes that still read as rows): its rows kept, one
                // index over every id, within the limit.
                const int64_t span = int64_t(l.maxID) - l.minID + 1;
                const bool right = l.ran.Clean() && !l.asked &&
                                   (l.outcome == tables::Outcome::Refused
                                        ? l.tableKept && l.named
                                        : l.outcome == tables::Outcome::Loaded && l.rows >= 3 && span > 0 && span <= (1 << 24) &&
                                              l.byIdBytes == size_t(span) * sizeof(void*));
                wrong += !right;
                if (!right && l.ran.Clean() && wrong <= 6)
                    std::printf("     offset %zu = 0x%08X: %s%s%s%s\n", at, value, l.outcome == tables::Outcome::Refused ? "refused: " : "loaded",
                                l.outcome == tables::Outcome::Refused ? l.why.c_str() : "", l.tableKept ? "" : ", the table changed or bytes kept",
                                l.named || l.outcome != tables::Outcome::Refused ? "" : ", no line names the file");
                if (!l.ran.Clean() && ++stopped <= 12)
                    std::printf("     offset %zu = 0x%08X: %s\n", at, value, l.ran.Text().c_str());
            }
        Check(!wrong, "no damaged header, section header or field metadata stops the load or leaves the table changed");
        std::printf("     %zu damaged files: %zu stopped the load, %zu asked an allocation the client could not give, %zu still loaded\n",
                    cases, stopped, asked, loaded);
    }

    /// Memory running out in the load's own code, at each of its allocations in turn.
    void OutOfMemory()
    {
        size_t runs = 0, escaped = 0, changed = 0;
        std::string first;
        for (long n = 0; n < 4096; ++n, ++runs)
        {
            const size_t failed = g_failed;
            const Loaded l = Union(Sections(), n);
            if (g_failed == failed)
                break;   // the load ran through: every allocation before it was failed once
            escaped += !l.ran.Clean();
            changed += l.ran.Clean() && !(l.outcome == tables::Outcome::Refused && l.tableKept);
            if (!l.ran.Clean() && first.empty())
                first = "allocation " + std::to_string(n) + ": " + l.ran.Text();
        }
        Check(runs > 0 && !escaped && !changed,
              "memory running out at any allocation of the load: no exception leaves it, the client's .dbc as Wow.exe loads it");
        std::printf("     %zu allocations failed in turn: %zu let an exception out of the load, %zu left the table changed%s%s\n", runs,
                    escaped, changed, first.empty() ? "" : "; ", first.c_str());
    }

    // ParticleColor: the client's .dbc of ids 1000-1011, a retail file of other colours for them and of ids 1012-1015.
    using ColorTable = Table<wxl_db2::client::WowClientDB_ParticleColor>;
    constexpr const char* kColorDbc = "dbfilesclient\\particlecolor.dbc";
    constexpr const char* kColorDb2 = "dbfilesclient\\particlecolor.db2";

    std::unique_ptr<ColorTable> NewColor() { return std::make_unique<ColorTable>(off::WowClientDB_ParticleColorRec::LoadRecords); }

    const std::vector<uint8_t>& ColorDbc()
    {
        static const std::vector<uint8_t> dbc = [] {
            std::vector<std::vector<uint32_t>> rows;
            for (uint32_t id = 1000; id < 1012; ++id)
            {
                std::vector<uint32_t> row(10, 0xFF000000u | id);
                row[0] = id;
                rows.push_back(row);
            }
            return Dbc(10, rows);
        }();
        return dbc;
    }

    const std::vector<uint8_t>& ColorDb2()
    {
        static const std::vector<uint8_t> db2 = [] {
            test::wdc5w::Section s;
            for (uint32_t id = 1000; id < 1016; ++id)
                s.rows.push_back(test::wdc5w::Row{id, std::vector<uint32_t>(9, 0xFF00FF00u | id), {}});
            return test::wdc5w::Write(0xD58506F1u, {3, 3, 3}, {32, 32, 32}, {s});
        }();
        return db2;
    }

    struct Colored
    {
        Ran ran;
        std::unique_ptr<ColorTable> table;
        size_t bytes = 0;      // the client's allocator's bytes the load left
        size_t warnings = 0;
    };

    /// The client's .dbc and the retail file through the wrapped load, the (failAfter + 1)th allocation made to fail.
    Colored ColorLoad(long failAfter)
    {
        files::g_files.clear();
        files::g_files[kColorDbc] = ColorDbc();
        files::g_files[kColorDb2] = ColorDb2();
        g_line.clear(), g_warning = false, g_warnings = 0;
        Colored c;
        c.table = NewColor();
        ColorTable* t = c.table.get();
        const size_t before = files::g_live;
        g_failAfter = failAfter;
        c.ran = Run([&] { wxl_db2::native::WowClientDB_Common_ParticleColorRec_Load(&t->db, nullptr, "test", 1); });
        g_failAfter = -1;
        c.bytes = files::g_live - before;
        c.warnings = g_warnings;
        if (c.ran.faulted)
            c.table.release();   // a load that was stopped leaves its table to the process
        return c;
    }

    /// Each allocation of the join failed in turn: the join goes through as with memory to spare, or ends with one
    /// warning line and the client's table as Wow.exe loads it.
    void ColorSweep(const char* what, const ColorTable& wow, const ColorTable& joined, size_t joinedBytes)
    {
        const uint32_t strings = DbcStrings(ColorDbc());
        size_t runs = 0, escaped = 0, changed = 0, through = 0, kept = 0;
        std::string first, lines;
        for (long n = 0; n < 4096; ++n, ++runs)
        {
            const size_t failed = g_failed;
            const Colored c = ColorLoad(n);
            if (g_failed == failed)
                break;   // the load ran through: every allocation before it was failed once
            if (!c.ran.Clean())
            {
                ++escaped;
                if (first.empty())
                    first = "allocation " + std::to_string(n) + ": " + c.ran.Text();
                continue;
            }
            std::string why;
            if (!c.warnings && c.bytes == joinedBytes && Same(joined, *c.table, strings, why))
                ++through;
            else if (c.warnings == 1 && g_warning && c.bytes == c.table->Kept(strings) && Same(wow, *c.table, strings, why))
            {
                ++kept;
                if (lines.find(g_line) == std::string::npos)
                    lines += "\n       " + g_line;
            }
            else
                ++changed;
        }
        Check(runs > 0 && !escaped && !changed,
              (std::string("memory running out at any allocation of the particle colour join (") + what +
               "): no exception leaves it, it goes through or the client's ParticleColor stays with one warning line")
                  .c_str());
        std::printf("     %s: %zu allocations failed in turn: %zu joined anyway, %zu left the client's table, %zu let an "
                    "exception out, %zu changed it otherwise%s%s; the lines:%s\n",
                    what, runs, through, kept, escaped, changed, first.empty() ? "" : "; ", first.c_str(), lines.c_str());
    }

    /// Memory running out in the particle colour join (tables::JoinParticleColorTable), at each of its allocations.
    void ParticleColors()
    {
        tables::SetParticleColorLog(&Log);
        tables::SetRetailParticleColors(true);
        files::g_files.clear();
        files::g_files[kColorDbc] = ColorDbc();
        const std::unique_ptr<ColorTable> wow = NewColor();
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(off::WowClientDB_Common_ParticleColorRec::Load)(
            &wow->db, nullptr, "test", 1);

        // With memory to spare: the retail colours win over the client's of their ids, the 4 ids more added.
        const Colored base = ColorLoad(-1);
        const tables::Report& r = tables::ParticleColorTableReport();
        const auto& d = base.table->db;
        const auto rec = [&](int32_t id) { return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr; };
        Check(wow->db.m_loaded && wow->db.m_numRecords == 12 && base.ran.Clean() && r.outcome == tables::Outcome::Loaded &&
                  r.replacedRows == 12 && d.m_numRecords == 16 && d.m_minID == 1000 && d.m_maxID == 1015 && rec(1000) &&
                  rec(1000)->m_start[0] == (0xFF00FF00u | 1000) && rec(1015) && !base.warnings,
              "the particle colour join with memory to spare: 12 client rows take the retail colours, 4 ids added");

        // The retail table held here: the join takes it without decoding it, every allocation failed is the join's.
        std::string error;
        catalog::Held held = catalog::Hold(catalog::kParticleColor, &error);
        Check(bool(held), ("the retail ParticleColor decodes " + error).c_str());
        ColorSweep("the retail table held", *wow, *base.table, base.bytes);
        // Then decoded by the join: a table refused while decoding stays refused for the process, so this runs last.
        held.Reset();
        ColorSweep("decoded by the join", *wow, *base.table, base.bytes);
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    files::Install();
    namespace off = wxl::offsets;
    wxl::stock::Stub(off::SFile::OpenEx, reinterpret_cast<const void*>(&StandOpenEx));
    wxl::stock::Stub(off::SFileReadFile, reinterpret_cast<const void*>(&StandReadFile));
    wxl::stock::Stub(off::SFileCloseFile, reinterpret_cast<const void*>(&StandCloseFile));
    wxl::stock::Stub(off::SMemAlloc, reinterpret_cast<const void*>(&StandAlloc));
    wxl::stock::Stub(off::SMemFree, reinterpret_cast<const void*>(&StandFree));
    tables::SetLog(&Log);
    tables::SetJoinLog(&Log);

    // Every case, or the one argv[2] names: a case that damages the heap ends the program, the others then run alone.
    struct Case
    {
        const char* name;
        void (*run)();
    };
    const Case cases[] = {
        {"valid", &Valid},         {"overflow", &RecordBytesOverflow}, {"id-column", &IdColumn},
        {"id-span", &IdSpan},      {"negative-id", &NegativeId},       {"joined", &Joined},
        {"truncated", &Truncated}, {"damaged", &Damaged},              {"out-of-memory", &OutOfMemory},
        {"particle-color", &ParticleColors},
    };
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    for (const Case& c : cases)
        if (argc < 3 || !std::strcmp(argv[2], c.name))
        {
            std::printf("[%s]\n", c.name);
            c.run();
        }
    return wxl::stock::Result();
}
