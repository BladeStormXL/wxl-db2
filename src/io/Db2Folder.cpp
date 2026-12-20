// SPDX-License-Identifier: GPL-3.0-or-later
// The DB2 folder beside the client's DBFilesClient\ (io/Db2Folder.hpp).

#include "Db2Folder.hpp"

#include <cctype>

namespace wxl_db2
{
    namespace
    {
        constexpr std::string_view kDbcFolder = "DBFilesClient";
        constexpr std::string_view kDb2Folder = "DB2FilesClient";

        bool SameText(std::string_view a, std::string_view b)
        {
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); ++i)
                if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
                    return false;
            return true;
        }

        bool IsSeparator(char c) { return c == '\\' || c == '/'; }
    }

    std::string Db2FolderPath(std::string_view path)
    {
        constexpr std::string_view kExtension = ".db2";
        if (path.size() <= kExtension.size() || !SameText(path.substr(path.size() - kExtension.size()), kExtension))
            return {};
        // The folders only, not the file's own name; the last DBFilesClient folder (a map's, a locale's parent).
        const size_t file = path.find_last_of("\\/");
        if (file == std::string_view::npos)
            return {};
        size_t found = std::string_view::npos;
        for (size_t start = 0; start < file;)
        {
            size_t end = start;
            while (end < file && !IsSeparator(path[end]))
                ++end;
            if (SameText(path.substr(start, end - start), kDbcFolder))
                found = start;
            start = end + 1;
        }
        if (found == std::string_view::npos)
            return {};
        std::string out(path.substr(0, found));
        out.append(kDb2Folder).append(path.substr(found + kDbcFolder.size()));
        return out;
    }
}
