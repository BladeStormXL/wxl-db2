// SPDX-License-Identifier: GPL-3.0-or-later
// The retail weapon enchantment visual tables and the client's rows they make.
//
// Retail names a weapon enchantment's visual as SpellItemEnchantment.ItemVisual -> ItemVisuals, whose ModelFileID[5]
// holds one model FileDataID per weapon attachment 0..4 (ItemVisualsXEffect adds per-subclass rows, kits and scales the
// client 3.3.5 has no field for). The client 3.3.5 names an ItemVisualEffects row (a model path) per attachment
// instead: Build makes one ItemVisualEffects row per model FileDataID (ids after the client's own, the path the name
// tables give the FileDataID), the ItemVisuals rows naming them, and the SpellItemEnchantment rows of the retail visuals.
// A retail row wins over the client's of its id: an ItemVisuals row replaces the client's; an enchantment the client
// holds keeps its own row (what the server's enchantment does, its name) with the retail visual.

#pragma once

#include "catalog/Catalog.hpp"
#include "table/Db2Table.hpp"
#include "tables/ItemVisualRecords.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace wxl_db2::itemvisual
{
    /// The two retail tables, held from the catalogue (12.1.7 layouts; any layout hash of the same fields: an export
    /// rewrites them). The handles live as long as this object: the enchantments' names Build keeps point into the
    /// tables, so the object lives as long as they are read.
    class RetailTables
    {
    public:
        enum Index : uint8_t
        {
            Visuals,
            Enchantments,
            Count,
        };

        /// From the client's files (ItemVisuals.db2, SpellItemEnchantment.db2, DB2FilesClient\ before DBFilesClient\), held
        /// through the catalogue. False, with `error`, when one is absent or does not decode: then none is used.
        bool Load(std::string* error);
        /// From bytes in memory (tests), in Index order, decoded with the catalogue's definitions and held by this
        /// object alone.
        bool LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error);

        const Table& operator[](Index i) const { return *m_tables[i]; }
        static const char* FileName(Index i);

    private:
        catalog::Held m_tables[Count];
    };

    /// What Build could not carry or left out, counted.
    struct Lost
    {
        uint32_t modelless = 0;      // visuals without a model of their own (kits only: ItemVisualsXEffect)
        uint32_t heavy = 0;          // visuals over the emitter limit (the client's row of their id stays)
        uint32_t unnamedModels = 0;  // model slots whose FileDataID no name table names (the slot left empty)
        uint32_t absentModels = 0;   // model slots whose file the archives lack (the slot left empty)
        uint32_t emptyVisuals = 0;   // visuals all of whose slots were left empty (not made)
    };

    /// What a model file holds that Build weighs: its particle and ribbon emitters.
    struct ModelInfo
    {
        bool found = false;          // the archives hold the file
        uint32_t emitters = 0;       // particle emitters + ribbon emitters (M2 header)
    };

    /// A FileDataID's model path into `out` and true, or false (no name table names it).
    using ModelNameFn = std::function<bool(uint32_t fileDataId, std::string& out)>;
    /// The model file at `path`, weighed.
    using ModelInfoFn = std::function<ModelInfo(const std::string& path)>;

    struct Options
    {
        uint32_t maxEmitters = 15;   // a visual's emitters over its five slots; 0: no limit
        int32_t firstEffectId = 1;   // the first ItemVisualEffects id made (after the client's own)
    };

    /// One retail enchantment: its id, its visual, its name (valid while the tables live).
    struct Enchantment
    {
        int32_t id = 0;
        int32_t itemVisual = 0;
        const char* name = "";
    };

    /// The client's rows made from the retail tables, ids as Blizzard numbers them (the effects: synthetic).
    struct Built
    {
        std::vector<client::ItemVisualEffectsRec> effects;  // m_model points into `paths`
        std::vector<std::string> paths;
        std::vector<client::ItemVisualsRec> visuals;
        std::vector<uint32_t> visualEmitters;            // per `visuals` row
        std::vector<Enchantment> enchantments;           // every retail row that names a visual or none
        Lost lost;
    };

    /// The weight of an M2 file's bytes (MD20, or chunked with MD21): its particle and ribbon emitters; false when the
    /// bytes are no model this reads.
    bool CountEmitters(const uint8_t* bytes, size_t size, uint32_t& emitters);

    /// The rows the tables make (`t` must outlive `out`: the enchantments' names point into it).
    void Build(const RetailTables& t, const ModelNameFn& name, const ModelInfoFn& info, const Options& options, Built& out);
}
