// SPDX-License-Identifier: GPL-3.0-or-later
// Where a DB2 file is looked for: DB2FilesClient\ first, then DBFilesClient\, so the data can keep its .db2 files apart
// from the client's .dbc files (which stay in DBFilesClient\, where Wow.exe names them).

#pragma once

#include <string>
#include <string_view>

namespace wxl_db2
{
    /// `path` with its DBFilesClient folder named DB2FilesClient: DBFilesClient\chrraces.db2 -> DB2FilesClient\chrraces.db2,
    /// DBFilesClient\frFR\chrraces.db2 -> DB2FilesClient\frFR\chrraces.db2, World\Maps\<map>\DBFilesClient\ModelFilePath.db2
    /// -> World\Maps\<map>\DB2FilesClient\ModelFilePath.db2. "" when `path` is not a .db2 file or names no DBFilesClient
    /// folder: it is read only where it names.
    std::string Db2FolderPath(std::string_view path);

    /// Reads `path` through `read` (a bool(const std::string&) that tries one path): under DB2FilesClient\ first, then
    /// `path` itself. `from`, when given, gets the path that was read. False when neither was.
    template <class Read>
    bool ReadDb2(const std::string& path, Read&& read, std::string* from = nullptr)
    {
        if (const std::string first = Db2FolderPath(path); !first.empty() && read(first))
        {
            if (from)
                *from = first;
            return true;
        }
        if (!read(path))
            return false;
        if (from)
            *from = path;
        return true;
    }
}
