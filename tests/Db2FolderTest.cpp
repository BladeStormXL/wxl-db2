// SPDX-License-Identifier: GPL-3.0-or-later
// The DB2 folder (io/Db2Folder.hpp): a .db2 path's DB2FilesClient\ spelling, and a table read from DB2FilesClient\ when
// the data holds it there, else from DBFilesClient\, the locale's file included (DB2FilesClient\frFR\ before
// DBFilesClient\frFR\, both before the plain files). The files are made-up WDC5 files written as loose files under a
// temporary folder, the working directory (every case finds a loose file: a test process has no archives to ask).

#include "io/Db2Folder.hpp"
#include "table/Db2Table.hpp"
#include "table/TableLocale.hpp"

#include "Check.hpp"
#include "Wdc5Writer.hpp"

#include <windows.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    constexpr Field kFields[] = { { "ID" }, { "Value" } };
    constexpr Definition kDefinition{ "folder", "folder.db2", 0, kFields };

    std::string g_lastRead;   // the file the last Table::Load's time line named

    void Remember(const LoadTime& time) { g_lastRead = time.path; }

    /// A file of one row, id 1, whose Value tells which file it is; its header's locale field `locale`.
    void Write(const fs::path& path, uint32_t value, uint32_t locale = 0x1)
    {
        test::wdc5w::Section section;
        section.rows.push_back({ 1, { 1, value } });
        std::vector<uint8_t> bytes = test::wdc5w::Write(0, { 1, 1 }, { 32, 32 }, { section });
        std::memcpy(bytes.data() + 4 + 4 + 128 + 8 * 4, &locale, 4);   // the WDC5 header's locale field
        fs::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    }

    /// The Value of id 1 as Table::Load reads the table, 0 when it does not load.
    uint32_t Loaded()
    {
        g_lastRead.clear();
        Table table;
        std::string error;
        if (!table.Load(kDefinition, &error))
            return 0;
        const wdc5::Row* row = table.Find(1);
        return row ? table.Value(*row, "Value") : 0;
    }

    /// Table::Load gives `value` and its time line names `file`.
    void Expect(uint32_t value, const std::string& file, const char* what)
    {
        const uint32_t got = Loaded();
        Check(got == value && g_lastRead == file, (std::string(what) + ": " + g_lastRead).c_str());
    }

    /// ReadTableBytes (Prefetch's read) gives the plain path to note and reads `file`.
    void ExpectBytes(bool localized, const std::string& file, const char* what)
    {
        std::vector<uint8_t> bytes;
        std::string path, why, from;
        bool wasLocalized = !localized;
        const bool read = ReadTableBytes(kDefinition.filename, bytes, path, wasLocalized, why, &from);
        Check(read && wasLocalized == localized && path == "DBFilesClient\\folder.db2" && from == file,
              (std::string(what) + ": " + from).c_str());
    }

    void Paths()
    {
        Check(Db2FolderPath("DBFilesClient\\chrraces.db2") == "DB2FilesClient\\chrraces.db2", "path: the table folder");
        Check(Db2FolderPath("DBFilesClient\\frFR\\chrraces.db2") == "DB2FilesClient\\frFR\\chrraces.db2",
              "path: a locale's folder keeps its place");
        Check(Db2FolderPath("World\\Maps\\Azeroth\\DBFilesClient\\ModelFilePath.db2") ==
                  "World\\Maps\\Azeroth\\DB2FilesClient\\ModelFilePath.db2",
              "path: a map's folder");
        Check(Db2FolderPath("dbfilesclient/TextureFilePath.DB2") == "DB2FilesClient/TextureFilePath.DB2",
              "path: any case, either separator");
        Check(Db2FolderPath("DBFilesClient\\DBFilesClient.db2") == "DB2FilesClient\\DBFilesClient.db2",
              "path: the file's own name is left as it is");
        Check(Db2FolderPath("DBFilesClient\\Spell.dbc").empty(), "path: a .dbc stays where the client names it");
        Check(Db2FolderPath("DB2FilesClient\\chrraces.db2").empty(), "path: already under DB2FilesClient");
        Check(Db2FolderPath("chrraces.db2").empty(), "path: no folder");
        Check(Db2FolderPath("Data\\MyDBFilesClient\\chrraces.db2").empty(), "path: only a whole folder name");

        std::vector<std::string> asked;
        std::string from;
        const auto none = [&asked](const std::string& path) { return asked.push_back(path), false; };
        Check(!ReadDb2("DBFilesClient\\a.db2", none, &from) && asked.size() == 2 && asked[0] == "DB2FilesClient\\a.db2" &&
                  asked[1] == "DBFilesClient\\a.db2",
              "read: DB2FilesClient first, then DBFilesClient, false when neither answers");
        asked.clear();
        Check(!ReadDb2("DBFilesClient\\a.dbc", none) && asked.size() == 1 && asked[0] == "DBFilesClient\\a.dbc",
              "read: a .dbc asked once, as named");
        const auto plain = [](const std::string& path) { return path == "DBFilesClient\\a.db2"; };
        Check(ReadDb2("DBFilesClient\\a.db2", plain, &from) && from == "DBFilesClient\\a.db2", "read: the fallback named");
    }
}

int main()
{
    Paths();

    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-folder-" + std::to_string(GetCurrentProcessId()));
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    fs::create_directories(folder);
    const fs::path before = fs::current_path();
    fs::current_path(folder);
    SetLoadTimeLog(&Remember);

    // The plain file: DBFilesClient\ alone, then DB2FilesClient\ beside it.
    Write(folder / "DBFilesClient" / "folder.db2", 10);
    Expect(10, "DBFilesClient\\folder.db2", "plain: from DBFilesClient without DB2FilesClient");
    Write(folder / "DB2FilesClient" / "folder.db2", 20);
    Expect(20, "DB2FilesClient\\folder.db2", "plain: from DB2FilesClient when it holds the file");
    ExpectBytes(false, "DB2FilesClient\\folder.db2", "prefetch: the plain path noted, the DB2FilesClient file read");

    // The locale's file (frFR, header locale 0x4): before both plain files, DB2FilesClient\frFR\ before DBFilesClient\frFR\.
    // (No case without any locale's file: the archives would be asked, and a test process has none.)
    locale::SetLocaleForTest("frFR");
    Write(folder / "DBFilesClient" / "frFR" / "folder.db2", 30, 0x4);
    Expect(30, "DBFilesClient\\frFR\\folder.db2", "locale: from DBFilesClient\\frFR without DB2FilesClient\\frFR");
    Write(folder / "DB2FilesClient" / "frFR" / "folder.db2", 40, 0x4);
    Expect(40, "DB2FilesClient\\frFR\\folder.db2", "locale: from DB2FilesClient\\frFR when it holds the file");
    ExpectBytes(true, "DB2FilesClient\\frFR\\folder.db2", "prefetch: the locale's file read from DB2FilesClient\\frFR");
    // A DB2FilesClient\frFR\ file of another locale is refused: the next one is the plain file (DB2FilesClient\ first).
    Write(folder / "DB2FilesClient" / "frFR" / "folder.db2", 50, 0x1);
    Expect(20, "DB2FilesClient\\folder.db2", "locale: a refused locale's file gives the plain file");
    locale::SetLocaleForTest(nullptr);

    SetLoadTimeLog(nullptr);
    fs::current_path(before);
    fs::remove_all(folder, ignored);
    return test::Result();
}
