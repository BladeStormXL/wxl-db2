// SPDX-License-Identifier: GPL-3.0-or-later
// Names by FileDataID (names/PackNames.hpp): the listfiles read through the client's file layer, one pack each.

#include "names/PackNames.hpp"
#include "decode/Stopwatch.hpp"
#include "io/Db2Folder.hpp"
#include "names/DiskFiles.hpp"
#include "names/FdidPacks.hpp"
#include "names/FdidTables.hpp"

#include "wxl/Log.hpp"
#include "wxl/offsets/CMap.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wxl_db2::names
{
    namespace
    {
        namespace stock
        {
            inline const auto SFileOpenFile = reinterpret_cast<::wxl::offsets::SFileOpenFileFn>(::wxl::offsets::SFileOpenFile);
            inline const auto SFileGetFileSize = reinterpret_cast<::wxl::offsets::SFileGetFileSizeFn>(::wxl::offsets::SFileGetFileSize);
            inline const auto SFileReadFile = reinterpret_cast<::wxl::offsets::SFileReadFileFn>(::wxl::offsets::SFileReadFile);
            inline const auto SFileCloseFile = reinterpret_cast<::wxl::offsets::SFileCloseFileFn>(::wxl::offsets::SFileCloseFile);
            // Read through a pointer: MSVC 14.51 binds a reference to a fixed-address array to the wrong object.
            inline const char* const CMap_mapName = reinterpret_cast<const char*>(::wxl::offsets::CMap::mapName);
        }

        constexpr const char* kRootListfile = "listfile.csv";
        constexpr const char* kTextureTable = "DBFilesClient\\TextureFilePath.db2";
        constexpr const char* kModelTable = "DBFilesClient\\ModelFilePath.db2";
        constexpr const char* kMapTextureTable = "World\\Maps\\%s\\DBFilesClient\\TextureFilePath.db2";
        constexpr const char* kMapModelTable = "World\\Maps\\%s\\DBFilesClient\\ModelFilePath.db2";
        constexpr const char* kSoundTable = "DBFilesClient\\SoundFilePath.db2";
        constexpr const char* kMapSoundTable = "World\\Maps\\%s\\DBFilesClient\\SoundFilePath.db2";
        constexpr uint32_t kPiece = 1u << 20;

        wxl::mem::Account g_account("db2.fdid");
        wxl::mem::Account g_modelAccount("db2.fdid.models");
        wxl::mem::Account g_tableAccount("db2.fdid.tables");
        FdidPacks g_packs(g_account);
        FdidTables g_tables(g_tableAccount);
        bool g_listfileFallback = false;
        uint32_t g_generation = 0;     // grows when a table is added or the packs change
        std::recursive_mutex g_lock;
        char g_map[256] = {};
        char g_mapListfile[FdidPacks::kSourceSize] = {};
        char g_cacheFolder[kPathSize] = {};
        bool g_started = false;
        bool g_fullTold = false;

        /// A file of the client's archives (or folder archives), open while this lives.
        class ClientFile
        {
        public:
            explicit ClientFile(const char* name)
            {
                if (!stock::SFileOpenFile(name, &m_file))
                    m_file = nullptr;
            }
            ~ClientFile()
            {
                if (m_file)
                    stock::SFileCloseFile(m_file);
            }
            ClientFile(const ClientFile&) = delete;
            ClientFile& operator=(const ClientFile&) = delete;

            bool Open() const { return m_file != nullptr; }

            /// Its size; false past 4 GB or when the layer cannot tell.
            bool Size(uint32_t& size) const
            {
                uint32_t high = 0;
                size = stock::SFileGetFileSize(m_file, &high);
                return high == 0 && size != 0xFFFFFFFFu;
            }

            /// `size` bytes in order into `to`.
            bool Read(uint8_t* to, uint32_t size) const
            {
                for (uint32_t at = 0; at < size;)
                {
                    const uint32_t want = size - at < kPiece ? size - at : kPiece;
                    uint32_t got = 0;
                    stock::SFileReadFile(m_file, to + at, want, &got, nullptr, 0);
                    if (got == 0)
                        return false;
                    at += got;
                }
                return true;
            }

        private:
            void* m_file = nullptr;
        };

        /// The hash naming a listfile's cache, read in pieces (the whole listfile is read only to build).
        bool HashOf(const char* name, uint64_t& hash, uint32_t& size)
        {
            const ClientFile file(name);
            if (!file.Open() || !file.Size(size))
                return false;
            std::vector<uint8_t> piece(size < kPiece ? size : kPiece);
            hash = kFnvStart;
            for (uint32_t at = 0; at < size;)
            {
                const uint32_t want = size - at < kPiece ? size - at : kPiece;
                if (!file.Read(piece.data(), want))
                    return false;
                hash = Fnv1a64Piece(hash, {piece.data(), want});
                at += want;
            }
            return true;
        }

        bool ReadWhole(const char* name, std::vector<uint8_t>& out)
        {
            const ClientFile file(name);
            uint32_t size = 0;
            if (!file.Open() || !file.Size(size))
                return false;
            out.resize(size);
            return file.Read(out.data(), size);
        }

        /// One listfile's pack, from the cache when it holds this listfile's index, else built and cached.
        void AddPack(const char* name)
        {
            uint64_t hash = 0;
            uint32_t size = 0;
            if (!HashOf(name, hash, size))
                return;
            const char* folder = g_cacheFolder[0] ? g_cacheFolder : nullptr;
            PackInfo info;
            PackAdded added = g_packs.AddCached(name, hash, size, folder, info);
            if (added == PackAdded::NoCache)
            {
                std::vector<uint8_t> listfile;
                if (!ReadWhole(name, listfile))
                    return wxl::Log::Warn("names: {} could not be read", name);
                added = g_packs.AddBuilt(name, listfile, folder, info);
            }
            if (added == PackAdded::Cached || added == PackAdded::Built)
                ++g_generation;
            switch (added)
            {
            case PackAdded::Cached:
                return wxl::Log::Info("names: {}: {} rows from the cache, {} bytes kept", name, info.rows, info.keptBytes);
            case PackAdded::Built:
                return wxl::Log::Info("names: {}: {} rows built{}, {} bytes kept", name, info.rows,
                                      info.written ? " and cached" : " (cache not written)", info.keptBytes);
            case PackAdded::Known:
                return wxl::Log::Debug("names: {}: the same listfile as a pack already kept", name);
            case PackAdded::Full:
                if (!g_fullTold)
                    wxl::Log::Warn("names: {}: {} packs already kept, left out", name, FdidPacks::kPacks);
                g_fullTold = true;
                return;
            default:
                return wxl::Log::Warn("names: {}: its index did not open", name);
            }
        }

        /// One FileDataID table of the client's archives (or folder archives), merged over the tables kept so far: under
        /// DB2FilesClient\ first, else where `name` names it (io/Db2Folder.hpp); kept under `name` either way.
        /// `quiet`: an absent table is not worth a line (a map folder rarely carries its own).
        void AddTable(const char* name, bool quiet)
        {
            if (g_tables.Has(name))
                return;
            Stopwatch watch;
            std::vector<uint8_t> bytes;
            std::string from;   // the file read, the one the lines name
            if (!ReadDb2(name, [&bytes](const std::string& path) { return ReadWhole(path.c_str(), bytes); }, &from))
            {
                if (!quiet)
                    wxl::Log::Debug("names: {} not found", name);
                return;
            }
            const double readMs = watch.Lap();
            TableInfo info;
            const TableAdded added = g_tables.Add(name, std::move(bytes), info);
            const double indexMs = watch.Lap();
            switch (added)
            {
            case TableAdded::Added:
                ++g_generation;
                wxl::Log::Info("names: {}: {} rows, {} bytes kept; read in {:.2f} ms, indexed in {:.2f} ms", from, info.rows,
                               info.keptBytes, readMs, indexMs);
                if (info.replaced)
                    wxl::Log::Warn("names: {}: {} ids named otherwise by an earlier table: this table's names win", from,
                                   info.replaced);
                return;
            case TableAdded::Full:
                return wxl::Log::Warn("names: {}: {} tables already kept, left out", from, FdidTables::kTables);
            case TableAdded::Refused:
                return wxl::Log::Warn("names: {} refused: {}", from, info.reason.c_str());
            default:
                return;
            }
        }

        /// Tables (and, with the listfile fallback on, listfile packs) found on the first lookup after a map loads:
        /// the data's own tables once a session, then the current map's folder's. A later table wins on a conflict;
        /// the listfile packs are looked in only for ids no table names: the map's first, then the root's, then the
        /// other maps'.
        void FindPacks()
        {
            const char* map = stock::CMap_mapName;
            if (g_started && std::strncmp(map, g_map, sizeof g_map) == 0)
                return;
            const bool first = !g_started;
            g_started = true;
            const uint32_t generation = g_generation;
            const Stopwatch watch;
            if (first)
            {
                if (g_listfileFallback)
                {
                    char folder[kPathSize];
                    if (ModuleFolder(folder))
                        std::snprintf(g_cacheFolder, sizeof g_cacheFolder, "%s\\cache", folder);
                    else
                        wxl::Log::Warn("names: the extension's folder is unknown: indexes are not cached");
                }
                AddTable(kTextureTable, false);
                AddTable(kModelTable, false);
                AddTable(kSoundTable, true);   // .mp3 .ogg .wav: only data that ships newer sounds holds one
                if (!g_tables.Tables() && !g_listfileFallback)
                    wxl::Log::Warn("names: no TextureFilePath.db2 or ModelFilePath.db2 in the archives: ids resolve to fdid\\<id>.<ext>");
            }
            std::snprintf(g_map, sizeof g_map, "%s", map);
            g_mapListfile[0] = '\0';
            if (g_map[0])
            {
                char name[FdidPacks::kSourceSize];
                std::snprintf(name, sizeof name, kMapTextureTable, g_map);
                AddTable(name, true);
                std::snprintf(name, sizeof name, kMapModelTable, g_map);
                AddTable(name, true);
                std::snprintf(name, sizeof name, kMapSoundTable, g_map);
                AddTable(name, true);
                if (g_listfileFallback)
                {
                    std::snprintf(g_mapListfile, sizeof g_mapListfile, "World\\Maps\\%s\\listfile.csv", g_map);
                    if (!g_packs.Has(g_mapListfile))
                        AddPack(g_mapListfile);
                }
            }
            if (first && g_listfileFallback)
                AddPack(kRootListfile);
            const char* const order[] = {g_mapListfile, kRootListfile};
            g_packs.Order(order);
            // Once a session, then again only when a map's folder added a table or a pack (a map without its own adds nothing).
            if (first || g_generation != generation)
                wxl::Log::Info("names: {} tables, {} rows, {} bytes kept{}; this map's lookup took {:.2f} ms", g_tables.Tables(),
                               g_tables.Rows(), g_tables.Bytes(), g_listfileFallback ? "; listfile fallback on" : "", watch.Ms());
            else
                wxl::Log::Debug("names: {}: no table or pack of its own, {:.2f} ms", g_map, watch.Ms());
        }

        const char* Lookup(uint32_t id)
        {
            if (const char* name = g_tables.Name(id))
                return name;
            return g_listfileFallback ? g_packs.Name(id) : nullptr;
        }

        // --- model and map object paths back to their ids, for the callers that hold a path ---

        /// Model and map object stems by hash, sorted: one array of (hash, id) pairs, no string per row. The
        /// 64-bit FNV-1a of a stem stands for it.
        std::vector<std::pair<uint64_t, uint32_t>> g_models;
        uint32_t g_modelsFrom = ~0u;   // the generation the stems were built from
        size_t g_modelBytes = 0;

        /// Lowercase, backslashes, no extension: every spelling of one path gives the same key.
        void Stem(std::string_view path, std::string& out)
        {
            out.clear();
            for (char c : path)
                out.push_back(c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            const size_t dot = out.find_last_of('.');
            const size_t sep = out.find_last_of('\\');
            if (dot != std::string::npos && (sep == std::string::npos || dot > sep))
                out.resize(dot);
        }

        uint64_t HashOfStem(const std::string& stem)
        {
            return Fnv1a64Piece(kFnvStart, {reinterpret_cast<const uint8_t*>(stem.data()), stem.size()});
        }

        bool IsModel(std::string_view path)
        {
            const size_t dot = path.find_last_of('.');
            if (dot == std::string_view::npos)
                return false;
            std::string ext(path.substr(dot + 1));
            for (char& c : ext)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return ext == "m2" || ext == "mdx" || ext == "mdl" || ext == "wmo";
        }

        void IndexModels()
        {
            if (g_modelsFrom == g_generation)
                return;
            g_modelAccount.Free(g_modelBytes);
            g_models.clear();
            std::string stem;
            // Latest table first, then the listfile packs as added: the first to name a stem wins (the sort is stable).
            const auto add = [&](uint32_t id, const char* path) {
                if (IsModel(path))
                {
                    Stem(path, stem);
                    g_models.emplace_back(HashOfStem(stem), id);
                }
            };
            g_tables.ForEachName(add);
            if (g_listfileFallback)
                g_packs.ForEachName(add);
            std::stable_sort(g_models.begin(), g_models.end(),
                             [](const auto& a, const auto& b) { return a.first < b.first; });
            g_models.shrink_to_fit();
            g_modelBytes = g_models.size() * sizeof(g_models[0]);
            g_modelAccount.Load(0, g_modelBytes);
            g_modelsFrom = g_generation;
            wxl::Log::Info("names: {} model paths indexed back to their ids, {} bytes", g_models.size(), g_modelBytes);
        }
    }

    const char* Name(uint32_t id)
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        return Lookup(id);
    }

    bool NameOr(uint32_t id, const char* extension, char* out, uint32_t size)
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        if (!out || !size)
            return false;
        if (const char* name = Lookup(id))
        {
            const size_t length = std::strlen(name);
            if (length < size)
                return std::memcpy(out, name, length + 1), true;
        }
        char fallback[32];
        wxl::formats::FallbackName(id, extension ? extension : "", fallback);
        const size_t length = std::strlen(fallback);
        const size_t kept = length < size ? length : size - 1;
        std::memcpy(out, fallback, kept);
        out[kept] = '\0';
        return false;
    }

    void SetListfileFallback(bool on)
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        if (g_listfileFallback != on)
            g_started = false;   // the sources are looked for again on the next lookup
        g_listfileFallback = on;
    }

    uint32_t ModelId(const char* path)
    {
        if (!path || !*path)
            return 0;
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        IndexModels();
        std::string stem;
        Stem(path, stem);
        // The first row of the hash (the stable sort kept the precedence order): a 64-bit hash of a path stem.
        const uint64_t hash = HashOfStem(stem);
        const auto it = std::lower_bound(g_models.begin(), g_models.end(), hash,
                                         [](const auto& row, uint64_t h) { return row.first < h; });
        if (it != g_models.end() && it->first == hash)
            return it->second;
        return 0;
    }

    uint32_t Packs()
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        return g_tables.Tables() + g_packs.Packs();
    }
}
