// SPDX-License-Identifier: GPL-3.0-or-later
// A retail DB2 decoded straight into the client's table: its records, its index by id and its string block.

#pragma once

#include "tables/Binding.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::tables
{
    /// The fields of the client's WowClientDB<T> the load fills.
    struct ClientTable
    {
        int32_t* loaded;
        int32_t* numRecords;
        int32_t* maxID;
        int32_t* minID;
        const char** strings;
        void** records;
        void*** recordsById;
    };

    enum class Outcome : uint8_t
    {
        NoFile,   // the archives hold no such DB2: the client's own load runs
        Loaded,   // the table is filled from the DB2
        Refused,  // the DB2 does not decode under the binding: nothing written, the client's own load runs
    };

    /// What one load did and what it kept; memory in bytes.
    struct Report
    {
        Outcome outcome = Outcome::NoFile;
        uint32_t layout = 0;
        uint32_t rows = 0;               // records in the client's table (copies included)
        uint32_t stockRows = 0;          // of them, the client's own file's rows, kept as it loaded them
        uint32_t addedRows = 0;          // of them, the retail rows of ids the client's file lacks
        uint32_t shadowedRows = 0;       // retail rows left out: the client's file holds their id
        uint32_t replacedRows = 0;       // JoinRows, retailWins: the client's rows left out, a retail row holds their id
        uint32_t droppedRows = 0;        // JoinRows: the client's rows its caller left out (DropStockFn)
        uint32_t copies = 0;
        uint32_t sections = 0;
        uint32_t encryptedSections = 0;  // sections under a key
        uint32_t encryptedSkipped = 0;   // their rows left out: no key, the records are zero
        uint32_t untranslated[8] = {};   // per Untranslated column: rows holding a non-zero id
        uint32_t unnamed = 0;            // FileDataIDs no content pack names when the table loads (fallback names)
        size_t fileBytes = 0;
        size_t recordBytes = 0;
        size_t byIdBytes = 0;
        size_t stringBytes = 0;
        size_t sourceStringBytes = 0;    // the DB2's string blocks, for comparison
        size_t peakBytes = 0;            // the file and the table at once, the most the load holds
        double readMs = 0;               // LoadNative, AddNative: reading the DB2 through the client's file layer
        double decodeMs = 0;             // and decoding it into the client's records, joined to its own
        char why[160] = {};              // Refused: the reason
    };

    /// Fills `table` from `binding.file` when the archives hold it (under DB2FilesClient\ first, io/Db2Folder.hpp). The
    /// file is read through the client's file layer into one buffer of the client's allocator and freed before returning.
    Outcome LoadNative(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                       Report& report);

    /// Adds to `table`, which the client's own load just filled from its file (`stringBytes`: its string block's
    /// size), the retail rows of every id that file lacks: its rows, their bytes and strings stay as it loaded them,
    /// in one table with one index. A table the client left unloaded is filled as LoadNative fills it.
    Outcome AddNative(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, const char* file,
                      int32_t line, Report& report);

    /// Whether the client's row of a table is left out of a join (a row of a retail kit's own, say).
    using DropStockFn = bool (*)(const uint8_t* record, void* context);

    /// Joins to `table`, which the client's own load just filled from its file (`stringBytes`: its string block's
    /// size), `rows` records built from retail tables (not one DB2's columns: `records`, `binding.recordSize` bytes
    /// each, from the client's allocator, taken over and freed; the text fields `binding.bound` lists as String point
    /// at texts valid for the call). One table with one index and one string block: the client's kept rows first, their
    /// bytes and strings as it loaded them, then the built rows. `binding.retailWins`: a built row replaces the client's
    /// row of its id; else the client's stays (as AddNative). `drop` leaves other client rows out. A table the client
    /// left unloaded takes the built rows alone.
    Outcome JoinRows(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, uint8_t* records,
                     uint32_t rows, const char* file, int32_t line, Report& report, DropStockFn drop = nullptr,
                     void* context = nullptr);

    /// Whether the client's archives answer `name` (a .db2 under DB2FilesClient\ first, io/Db2Folder.hpp; a .dbc as named).
    bool FileExists(const char* name);

    /// The most ids one index by id may span (the lowest to the highest, a pointer each): 16 777 216, a 64 MiB
    /// index. The client exits on an allocation it cannot give (SMemAlloc 0x0076E540 reports it through
    /// SMem_ReportAllocationFailure 0x0076E4E0, which ends the process unless a debug flag is set), so a file whose
    /// ids are damaged must be refused before its index is asked for. The value is guessed: twice the largest id of any
    /// retail 12.1.7 table (TextureFileData's 8 585 101, a FileDataID); the tables loaded here reach 220 012
    /// (GroundEffectTexture) and the joined ones 652 249 (SpellVisualKitModelAttach).
    inline constexpr uint32_t kMaxIndexSlots = 1u << 24;

    /// The slots of an index over the ids `lowest`..`highest`; 0 when they span more than kMaxIndexSlots.
    constexpr size_t IndexSlots(int32_t lowest, int32_t highest)
    {
        const int64_t slots = int64_t{highest} - lowest + 1;
        return slots > 0 && slots <= int64_t{kMaxIndexSlots} ? static_cast<size_t>(slots) : 0;
    }

    /// Where the load's one line a table goes (warning true for a refused file); none by default.
    using LogFn = void (*)(bool warning, const char* text);
    void SetLog(LogFn log);
    /// Where JoinRows' one line a table goes (warning true when the client's table stayed); none by default.
    void SetJoinLog(LogFn log);
}
