// SPDX-License-Identifier: GPL-3.0-or-later
// The GlobalColor table (wxl/db2/GlobalColor.h, the named interface colours wxl-interface-extended reads), one case a process (wxl-db2
// reads a table once):
//   (no argument)  a made-up file read through its typed API;
//   --broken KIND  a made-up file damaged (truncated, magic, layout): no crash, Status() -1, no row, and a warning in the log (an empty
//                  file is GlobalColorStockTest.cpp's: it falls through to the client's archives);
//   --patch        a data patch's reduced copy, dbfilesclient\globalcolor.db2 under the folder $WXL_PATCH_DB names (an unpacked
//                  archive; skipped without it): retail's rows 12.1.7 (file WOWSTATIC_12_1_7_71067), reduced to those the
//                  patch's interface reads.

#include "TableApiHelpers.hpp"

#include <wxl/Db2.hpp>
#include <wxl/db2/GlobalColor.h>

#include <wxl/Core.hpp>
#include <wxl/abi/Plugin.h>

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    using namespace table_api_test;

    struct Want
    {
        uint32_t    id;
        const char* name;
        uint32_t    color;
    };

    std::vector<std::string> g_warnings; ///< the lines wxl::Log wrote at WARN or above

    void __cdecl Log(int level, const char*, const char* format, ...)
    {
        char line[1024];
        std::va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        std::printf("log: %s\n", line);
        if (level >= WXL_LOG_WARN) g_warnings.emplace_back(line);
    }

    WXL_Api MakeCore()
    {
        WXL_Api core;
        std::memset(&core, 0, sizeof core);
        core.structSize = sizeof core;
        core.apiVersion = WXL_API_VERSION;
        core.Log        = &Log;
        return core;
    }

    const WXL_Api g_core = MakeCore();

    bool Holds(const WXL_Db2GlobalColorApi& api, const Want& want)
    {
        WXL_Db2GlobalColorRow row = Fresh<WXL_Db2GlobalColorRow>();
        return api.Find(want.id, &row) == 1 && row.id == want.id && Same(row.luaConstantName, want.name) && row.color == want.color;
    }

    void CheckMadeUp(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kGlobalColor;
        WriteTable(folder, entry, { { 3 }, { 1 }, { 8 } });
        const WXL_Db2GlobalColorApi* api = wxl::Db2(&Service()).Get<WXL_Db2GlobalColorApi>();
        Check(api && api->Status() == 1 && api->Count() == 3, "a made-up GlobalColor: loaded, 3 rows");
        if (!api || api->Status() != 1) return;
        WXL_Db2GlobalColorRow row = Fresh<WXL_Db2GlobalColorRow>();
        Check(api->At(0, &row) == 1 && row.id == 3 && Same(row.luaConstantName, TextOf(entry, 0, 0, 3)) &&
                  row.color == ValueOf(entry, 1, 0, { 3 }),
              "At(0): the first row in file order, its name and its colour");
        Check(Holds(*api, { 1, TextOf(entry, 0, 0, 1).c_str(), ValueOf(entry, 1, 0, { 1 }) }), "Find(1): name and colour");
        row = Fresh<WXL_Db2GlobalColorRow>();
        Check(api->Find(8, &row) == 1 && row.luaConstantName && !*row.luaConstantName, "a row holding no name reads \"\", never null");
        Check(api->Find(2, nullptr) == 0, "an absent id: 0");
    }

    /// A made-up file damaged as `kind` says; false for an unknown kind.
    bool CheckBroken(const fs::path& folder, const std::string& kind)
    {
        const catalog::Entry& entry = catalog::kGlobalColor;
        WriteTable(folder, entry, { { 3 }, { 1 }, { 8 } });
        const fs::path file = folder / "DBFilesClient" / "globalcolor.db2";
        std::vector<char> bytes(size_t(fs::file_size(file)));
        {
            std::ifstream in(file, std::ios::binary);
            in.read(bytes.data(), std::streamsize(bytes.size()));
        }
        if (kind == "truncated") bytes.resize(bytes.size() / 2);
        else if (kind == "magic") std::memcpy(bytes.data(), "WDCX", 4);
        else if (kind == "layout") bytes[156] = char(bytes[156] ^ 0xFF); // the header's layout hash (WDC5: offset 156)
        else return false;
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(bytes.data(), std::streamsize(bytes.size()));
        }
        const WXL_Db2GlobalColorApi* api = wxl::Db2(&Service()).Get<WXL_Db2GlobalColorApi>();
        const int status = api ? api->Status() : 1;
        WXL_Db2GlobalColorRow row = Fresh<WXL_Db2GlobalColorRow>();
        const std::string what = "a GlobalColor file damaged (" + kind + "): ";
        Check(api && status == -1, (what + "Status() -1, refused (" + std::to_string(status) + ")").c_str());
        Check(api && api->Count() == 0 && api->At(0, &row) == 0 && api->Find(1, &row) == 0, (what + "no row").c_str());
        bool warned = false;
        for (const std::string& line : g_warnings) warned = warned || line.find("GlobalColor") != std::string::npos;
        Check(warned, (what + "a warning names the table").c_str());
        return true;
    }

    void CheckPatch(const fs::path& folder, const fs::path& table)
    {
        fs::copy_file(table, folder / "DBFilesClient" / "globalcolor.db2", fs::copy_options::overwrite_existing);
        const WXL_Db2GlobalColorApi* api = wxl::Db2(&Service()).Get<WXL_Db2GlobalColorApi>();
        Check(api && api->Status() == 1, "the patch's globalcolor.db2: loaded (layout 760E0516)");
        if (!api || api->Status() != 1) return;
        const uint32_t count = api->Count();
        Check(count == 73, "the patch's globalcolor.db2: 73 rows, the names its interface and the extension read");
        WXL_Db2GlobalColorRow row = Fresh<WXL_Db2GlobalColorRow>();
        Check(api->At(0, &row) == 1 && row.id == 1 && Same(row.luaConstantName, "NORMAL_FONT_COLOR") && row.color == 0xFFFFD200u,
              "At(0): NORMAL_FONT_COLOR, row 1, 0xFFFFD200");
        const Want wants[] = {
            { 4, "RED_FONT_COLOR", 0xFFFF2020u },          { 30, "PURE_RED_COLOR", 0xFFCC0000u },
            { 98, "PURE_RED_COLOR", 0xFFFF0000u },         { 112, "ITEM_POOR_COLOR", 0xFF9D9D9Du },
            { 115, "ITEM_WOW_TOKEN_COLOR", 0xFF00CCFFu },  { 118, "ITEM_ARTIFACT_COLOR", 0xFFE6CC80u },
            { 119, "ITEM_SCALING_STAT_COLOR", 0xFF00CCFFu }, { 120, "ITEM_SUPERIOR_COLOR", 0xFF0070DDu },
            { 191, "PANEL_BACKGROUND_COLOR", 0xCC1F1E21u }, { 240, "SPELLBOOK_FONT_COLOR", 0xFF2E1B0Fu },
        };
        bool all = true;
        for (const Want& want : wants) all = all && Holds(*api, want);
        Check(all, "retail's rows by id: RED_FONT_COLOR, both PURE_RED_COLOR, the quality colours, PANEL_BACKGROUND_COLOR, SPELLBOOK_FONT_COLOR");
        Check(api->Find(100, nullptr) == 0, "a row no file reads (100, TRIVIAL_DIFFICULTY_COLOR) is not in the reduced table");
        std::set<std::string> names;
        bool named = true;
        for (uint32_t i = 0; i < count; ++i)
        {
            row = Fresh<WXL_Db2GlobalColorRow>();
            named = named && api->At(i, &row) == 1 && row.luaConstantName && *row.luaConstantName;
            if (named) names.insert(row.luaConstantName);
        }
        Check(named && names.size() == 72, "every row has its name: 72 names, PURE_RED_COLOR on two rows");
    }
}

int main(int argc, char** argv)
{
    wxl::Bind(&g_core, "wxl-db2", "test");
    const bool        patch  = argc > 1 && std::strcmp(argv[1], "--patch") == 0;
    const std::string broken = argc > 2 && std::strcmp(argv[1], "--broken") == 0 ? argv[2] : "";
    fs::path          table;
    if (patch)
    {
        const char* dir = std::getenv("WXL_PATCH_DB");
        if (dir && *dir) table = fs::path(dir) / "dbfilesclient" / "globalcolor.db2";
        if (table.empty() || !fs::exists(table))
        {
            std::printf("skipped: no globalcolor.db2 (set WXL_PATCH_DB to the folder that holds dbfilesclient\\globalcolor.db2)\n");
            return 77;
        }
    }
    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-globalcolor-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    const fs::path before = fs::current_path();
    fs::current_path(folder);

    if (patch) CheckPatch(folder, table);
    else if (!broken.empty()) Check(CheckBroken(folder, broken), ("a known damage: " + broken).c_str());
    else CheckMadeUp(folder);

    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
