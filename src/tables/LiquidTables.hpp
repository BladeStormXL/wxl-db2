// SPDX-License-Identifier: GPL-3.0-or-later
// The client's liquid tables (LiquidType, LiquidMaterial) filled from retail DB2 files when the archives hold them.

#pragma once

#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// Fills the client's table object `db` (a WowClientDB<LiquidTypeRec>) from LiquidType.db2 (DB2FilesClient\ before
    /// DBFilesClient\); false when the archives hold none or it does not decode (nothing written: the client's own load runs).
    bool LoadLiquidType(void* db, const char* file, int32_t line);
    bool LoadLiquidMaterial(void* db, const char* file, int32_t line);

    /// After the client's own load of its file (`stringBytes`: the file's string block): the DB2's rows of the ids
    /// the file lacks added to the client's table, its own rows kept as they are.
    void AddLiquidType(void* db, const char* file, int32_t line, uint32_t stringBytes);
    void AddLiquidMaterial(void* db, const char* file, int32_t line, uint32_t stringBytes);

    /// The whole wrapped load of each table: the client's .dbc as the client reads it and the DB2's other ids, or
    /// the DB2 alone when the archives hold no .dbc.
    void LoadLiquidTypeTable(void* db, const char* file, int32_t line);
    void LoadLiquidMaterialTable(void* db, const char* file, int32_t line);

    /// On a stock image (no static constructor ran): gives wxl::offsets::g_liquidTypeDB and g_liquidMaterialDB
    /// a table of virtuals whose LoadRecords is Wow.exe's, then loads both through the wrapped loads.
    void LoadStockImageLiquidTables(const char* file = "LiquidTables", int32_t line = 0);

    /// The last load of each table.
    const Report& LiquidTypeReport();
    const Report& LiquidMaterialReport();
}
