// SPDX-License-Identifier: GPL-3.0-or-later
// The client's display tables (CreatureDisplayInfo, CreatureDisplayInfoExtra, CreatureModelData,
// GameObjectDisplayInfo) and Emotes joined to the retail DB2 files when the archives hold them: the client's own rows
// kept, the retail rows of the ids its files lack added, their ids as Blizzard numbers them.

#pragma once

#include "tables/DisplayRecords.hpp"
#include "tables/NativeTable.hpp"

#include <cstdint>
#include <vector>

namespace wxl_db2::tables
{
    /// The tables, in the order of their reports.
    enum class DisplayTable : uint8_t
    {
        CreatureDisplayInfo,
        CreatureDisplayInfoExtra,
        CreatureModelData,
        GameObjectDisplayInfo,
        Emotes,
        Count,
    };

    /// The whole wrapped load of a table (`db` the client's WowClientDB<T>): the client's .dbc as the client reads it
    /// and the DB2's other ids, or the DB2 alone when the archives hold no .dbc.
    void LoadDisplayTable(DisplayTable table, void* db, const char* file, int32_t line);

    /// After a native load: the DB2's rows of the ids the file lacks (stringBytes: the file's string block).
    void AddDisplayTable(DisplayTable table, void* db, const char* file, int32_t line, uint32_t stringBytes);
    /// Without a .dbc: the DB2 alone; false when the archives hold none or it does not decode.
    bool LoadDisplayTableAlone(DisplayTable table, void* db, const char* file, int32_t line);

    /// The last load of each table.
    const Report& DisplayTableReport(DisplayTable table);
    const char* DisplayTableName(DisplayTable table);

    /// A race the client's ChrRaces lacks and the CreatureDisplayInfoExtra rows of it the check left out.
    struct MissingRace
    {
        static constexpr uint32_t kExamples = 5;
        int32_t race = 0;
        uint32_t extras = 0;               // its extra rows left out of the index
        uint32_t ownExtras = 0;            // of them, the client's own (its .dbc's)
        uint32_t displays = 0;             // CreatureDisplayInfo rows of those extra rows shown without one
        int32_t examples[kExamples] = {};  // the first extra ids left out, in the table's order
    };

    /// What keeping the rows usable did.
    struct DisplayCheck
    {
        uint32_t extrasHidden = 0;    // CreatureDisplayInfoExtra rows of a race the client's ChrRaces lacks (own or added)
        uint32_t ownExtrasHidden = 0; // of them, the client's own
        uint32_t displaysHidden = 0;  // added CreatureDisplayInfo rows whose model CreatureModelData lacks
        uint32_t extrasCleared = 0;   // CreatureDisplayInfo rows shown without their extra row: extra id set to 0
        std::vector<MissingRace> races; // each race of the left out extra rows, by id
    };

    /// The client sizes its character variations by ChrRaces' largest id (CCharacterComponent::Initialize, Wow.exe
    /// 0x004F1D94: (maxID + 1) x 2 entries, race x 2 + sex) and indexes them by an extra row's race with no bound
    /// (CGUnit_C::BuildComponentObject, 0x0071D010; the read past them faults in ComponentValidateSkin, 0x004F3C5B):
    /// an extra row of a race ChrRaces lacks leaves the index, the client's own as the added ones (a .dbc of the
    /// archives can hold one: the Pandarens' 24 before chrraces.db2 held it). A display of such a row, own or added,
    /// keeps none (0).
    /// CGUnit_C::RefreshDataPointers (0x0072D940) reads the model row of a display without checking it (+0x34, +0x4):
    /// an added display whose model is missing leaves the index; one whose extra row is missing keeps none (0). The
    /// client's own rows are otherwise never touched. `added*`: the first added row of each table (its own rows come
    /// first).
    DisplayCheck KeepDisplaysUsable(client::WowClientDB_Display<client::CreatureDisplayInfoRec>& displays, int32_t addedDisplays,
                                    client::WowClientDB_Display<client::CreatureDisplayInfoExtraRec>& extras, int32_t addedExtras,
                                    const client::WowClientDB_Display<client::CreatureModelDataRec>& models,
                                    const client::WowClientDB_Base& races, void* const* racesById);

    /// Runs the check on the client's tables once CreatureDisplayInfo, CreatureDisplayInfoExtra and CreatureModelData
    /// are loaded (each of their loads calls it; ChrRaces loads before them, StaticDBLoadAll 0x006337D0).
    void CheckClientDisplays();
    /// Where the check's lines go: a warning per race ChrRaces lacks, then its summary (a warning when it left rows
    /// out); none by default.
    void SetDisplayLog(LogFn log);
    /// When on: retail rows in CreatureDisplayInfo.db2 and CreatureModelData.db2 replace the client's rows of the same
    /// ids (preserving untranslated stock fields such as sound and blood ids). Off by default until configured.
    void SetRetailDisplayOverrides(bool on);
}
