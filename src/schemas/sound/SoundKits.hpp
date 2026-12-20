// SPDX-License-Identifier: GPL-3.0-or-later
// The retail sound kits (SoundKit, SoundKitEntry), and a kit as the client's sound engine holds one of its own.
//
// Blizzard turned SoundEntries into SoundKit keeping the ids: a retail sound id is a SoundKit id, and the client plays
// it as a SoundEntries id. A kit is its SoundKit row and the SoundKitEntry rows naming it (one file each).

#pragma once

#include "catalog/Catalog.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::sound
{
    /// The files a client kit holds (VSOUNDKITDEF::m_files, SoundEntries' File[10]).
    constexpr uint32_t kClientFiles = 10;

    struct KitFile
    {
        uint32_t entryId = 0;
        uint32_t fileDataId = 0;
        uint32_t frequency = 0;
        float volume = 1.0f;
        uint32_t condition = 0;   // PlayerConditionID
    };

    /// A SoundKit row and its entries, by entry id.
    struct Kit
    {
        uint32_t id = 0;
        uint32_t soundType = 0;
        float volume = 1.0f;
        uint32_t flags = 0;
        float minDistance = 0.0f;
        float distanceCutoff = 0.0f;
        uint32_t advancedId = 0;   // SoundKitAdvancedID: a retail table the client does not have
        std::vector<KitFile> files;
    };

    /// The two tables (held) and the entries of each kit, by kit.
    class KitTables
    {
    public:
        /// From the client's files (SoundKit.db2, SoundKitEntry.db2, DB2FilesClient\ before DBFilesClient\).
        bool Load(std::string* error);
        /// From bytes in memory (tests).
        bool LoadBytes(const void* kits, size_t kitBytes, const void* entries, size_t entryBytes, std::string* error);

        bool Find(uint32_t id, Kit& out) const;
        uint32_t Kits() const { return static_cast<uint32_t>(m_kits->Rows().size()); }
        uint32_t Entries() const { return static_cast<uint32_t>(m_byKit.size()); }
        uint32_t MaxId() const { return m_maxId; }
        size_t Bytes() const;

    private:
        void Index();
        /// Lets go of both tables and the index (a refused load keeps none).
        void Release();
        /// Whether every kit id is one the client's kit array may hold (kMaxKitId); `error` says which is not.
        bool InRange(std::string* error);

        // Held for as long as the object lives: Find reads both. Let go when a load is refused.
        catalog::Held m_kits, m_entries;
        std::vector<std::pair<uint32_t, uint32_t>> m_byKit;   // (kit id, entry row), sorted by kit then entry id
        uint32_t m_maxId = 0;
    };

    /// What the client's VSOUNDKITDEF takes from a kit (SI2::InitSoundKitLookup, Wow.exe 0x004CD4A0, fills it from a
    /// SoundEntries row).
    struct ClientKit
    {
        int32_t id = 0;
        int32_t numFiles = 0;
        std::string files[kClientFiles];       // the paths the client opens
        int32_t frequencies[kClientFiles] = {};
        float minDistance = 0.0f;
        float distanceCutoff = 0.0f;
        float volume = 1.0f;
        uint32_t flags = 0;
        uint32_t leftOut = 0;      // entries past the client's ten
        uint32_t conditional = 0;  // entries under a player condition, left out
        uint32_t unnamed = 0;      // files no name table names: the fallback name
    };

    /// The flags of SoundKit the client reads (PlaySoundKit, Wow.exe 0x004C6A40): 0x20 no duplicates, 0x200 looping,
    /// 0x400 varied pitch, 0x800 varied volume.
    constexpr uint32_t kClientFlags = 0x20 | 0x200 | 0x400 | 0x800;

    /// The largest kit id the tables may hold: the client keeps a pointer for every id up to the largest served
    /// (SI2's kit array, schemas/sound/KitServer), and exits on an allocation it cannot give. The value is guessed:
    /// the limit of a table's index by id (tables/NativeTable.hpp: 16 777 216 slots); SoundKit 12.1.7 reaches 378 391.
    inline constexpr uint32_t kMaxKitId = (1u << 24) - 1;

    /// A FileDataID's path, or null when no table names it.
    using NameFn = const char* (*)(uint32_t fileDataId);

    /// A retail kit as the client holds a kit. See wxl_docs/extensions/wxl-db2/retail-conversions.md
    /// for each field's source.
    ClientKit Translate(const Kit& kit, NameFn name);

    // --- the process's kits, loaded on the first call ---

    /// The retail kit of `id`; false when the tables are absent or refused, or name no such kit.
    bool FindKit(uint32_t id, Kit& out);
    /// The kit as the client holds it, names resolved by wxl.fdid.
    bool FindClientKit(uint32_t id, ClientKit& out);
    /// The largest kit id (0 before the tables load or without them).
    uint32_t MaxKitId();
    /// Whether the tables loaded (they are looked for once).
    bool KitsLoaded();
}
