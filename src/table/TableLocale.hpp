// SPDX-License-Identifier: GPL-3.0-or-later
// The language of the tables' texts: a retail DB2 file holds the texts of one locale, so a table is read from the file
// of the client's locale, <locale>\<name>.db2, when the data holds one, else from <name>.db2; each under DB2FilesClient\
// first, then under DBFilesClient\ (io/Db2Folder.hpp).

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace wxl_db2::locale
{
    using LogFn = void (*)(bool warning, const char* text);

    /// On: the client's locale is read at the first table load and the locale's files are tried first. Off (the
    /// default, and the tests'): every table from its own file. `log` gets the locale line and one line per table.
    void Configure(bool on, LogFn log);

    /// The locale tables are read in instead of the client's (tests; nullptr: the client's again). It turns the
    /// locale's files on without reading the client.
    void SetLocaleForTest(const char* name);

    /// The locale whose files are tried first: "" when off or when the client's locale is enUS (the plain files' own).
    const std::string& Current();

    /// The locale's index in the client's list (s_iniLocaleNames: enUS koKR frFR deDE zhCN zhTW esES esMX ruRU), -1 when
    /// it is not there. The DB2 header's locale field is 1 << index (enUS 0x1 and frFR 0x4 measured on 12.1.7 files).
    int Index(std::string_view name);

    /// The locale field of a WDC3, WDC4 or WDC5 header; false when the bytes are not one.
    bool HeaderLocale(const uint8_t* bytes, size_t size, uint32_t& locale);

    /// `path` with the locale's folder before its file name: DBFilesClient\chrraces.db2 -> DBFilesClient\frFR\chrraces.db2.
    std::string LocalizedPath(std::string_view path, std::string_view name);

    /// Whether a file read from the locale's folder is of that locale (its header's locale field), else why not.
    bool Accept(const uint8_t* bytes, size_t size, std::string_view name, std::string* why);

    /// A table's file, logged once per path: read in the locale (`localized`), or the plain file and why.
    void Note(std::string_view path, bool localized, std::string_view why);
}
