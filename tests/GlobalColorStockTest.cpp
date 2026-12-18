// SPDX-License-Identifier: GPL-3.0-or-later
// An empty GlobalColor file, on the stock image (skipped without $WXL_WOW_EXE): an empty loose file is no file (io/ClientFile.cpp), so the
// loader then asks the client's archives (SFile::OpenEx 0x00424B50), answered here from memory (tables/StockFiles.hpp) with an empty file
// too, which reads as absent. No crash, Status() 0, no row, and a warning naming the table.

#include "StockImage.hpp"
#include "TableApiHelpers.hpp"
#include "tables/StockFiles.hpp"

#include <wxl/Core.hpp>
#include <wxl/Db2.hpp>
#include <wxl/abi/Plugin.h>
#include <wxl/db2/GlobalColor.h>

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using namespace table_api_test;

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
    wxl_db2::stockfiles::Install();
    wxl_db2::stockfiles::g_files["dbfilesclient\\globalcolor.db2"] = {};
    wxl::Bind(&g_core, "wxl-db2", "test");

    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-globalcolor-stock-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    const fs::path before = fs::current_path();
    fs::current_path(folder);
    std::ofstream(folder / "DBFilesClient" / "globalcolor.db2", std::ios::binary | std::ios::trunc).close();

    const WXL_Db2GlobalColorApi* api = wxl::Db2(&Service()).Get<WXL_Db2GlobalColorApi>();
    const int status = api ? api->Status() : 1;
    WXL_Db2GlobalColorRow row = Fresh<WXL_Db2GlobalColorRow>();
    Check(api && status == 0, ("an empty GlobalColor file, loose and in the archives: read as absent, Status() 0 (" + std::to_string(status) + ")").c_str());
    Check(api && api->Count() == 0 && api->At(0, &row) == 0 && api->Find(1, &row) == 0, "an empty GlobalColor file: no row");
    bool warned = false;
    for (const std::string& line : g_warnings) warned = warned || line.find("GlobalColor") != std::string::npos;
    Check(warned, "an empty GlobalColor file: a warning names the table");

    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
