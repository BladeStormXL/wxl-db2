// SPDX-License-Identifier: GPL-3.0-or-later
// Names by FileDataID for the whole process: the TextureFilePath / ModelFilePath tables of the archives (and, behind
// a developer setting, the content packs' listfiles).

#pragma once

#include <cstdint>

namespace wxl_db2::names
{
    /// Whether ids no table names are looked up in the listfile.csv packs too (default off; set before the first
    /// lookup). Without it no listfile.csv is read.
    void SetListfileFallback(bool on);

    /// The path of an id ('\' separators), valid for the session; null when no table names it. Tables are found
    /// on the first lookup after a map loads: the data's own `DBFilesClient\TextureFilePath.db2` and
    /// `ModelFilePath.db2` (once a session), then the current map's (`World\Maps\<map>\DBFilesClient\...`); a
    /// later table wins on a conflict. Each is looked for under DB2FilesClient\ first (`DB2FilesClient\...`,
    /// `World\Maps\<map>\DB2FilesClient\...`), then under DBFilesClient\.
    const char* Name(uint32_t id);

    /// The path into `out` (`size` bytes) and true, else the fallback "fdid\<id>.<extension>" and false.
    bool NameOr(uint32_t id, const char* extension, char* out, uint32_t size);

    /// The FileDataID of a model or map object path (either separator, any case, extension optional), or 0.
    /// Its index is built on the first call, from the tables' model names, and again when a table is added.
    uint32_t ModelId(const char* path);

    /// How many tables (and listfile packs) are kept.
    uint32_t Packs();
}
