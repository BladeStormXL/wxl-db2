// SPDX-License-Identifier: GPL-3.0-or-later
// The appearance tables: held from the catalogue for the session, and indexed.

#include "AppearanceTables.hpp"
#include "Rules.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/gen/CharComponentTextureLayouts.gen.hpp"
#include "catalog/gen/CharComponentTextureSections.gen.hpp"
#include "catalog/gen/ChrCustItemGeoModify.gen.hpp"
#include "catalog/gen/ChrCustomizationBoneSet.gen.hpp"
#include "catalog/gen/ChrCustomizationChoice.gen.hpp"
#include "catalog/gen/ChrCustomizationCondModel.gen.hpp"
#include "catalog/gen/ChrCustomizationConversion.gen.hpp"
#include "catalog/gen/ChrCustomizationElement.gen.hpp"
#include "catalog/gen/ChrCustomizationGeoset.gen.hpp"
#include "catalog/gen/ChrCustomizationMaterial.gen.hpp"
#include "catalog/gen/ChrCustomizationOption.gen.hpp"
#include "catalog/gen/ChrCustomizationReq.gen.hpp"
#include "catalog/gen/ChrCustomizationReqChoice.gen.hpp"
#include "catalog/gen/ChrCustomizationSkinnedModel.gen.hpp"
#include "catalog/gen/ChrModel.gen.hpp"
#include "catalog/gen/ChrModelTextureLayer.gen.hpp"
#include "catalog/gen/ChrRaceXChrModel.gen.hpp"
#include "catalog/gen/ChrRaces.gen.hpp"
#include "catalog/gen/CreatureDisplayInfo.gen.hpp"
#include "catalog/gen/CreatureDisplayInfoGeosetData.gen.hpp"
#include "catalog/gen/CreatureDisplayInfoOption.gen.hpp"
#include "catalog/gen/CreatureModelData.gen.hpp"

#include "wxl/Log.hpp"

#include <algorithm>
#include <mutex>

using namespace wxl;

namespace wxl_db2::appearance
{
    namespace
    {
        StoreStatus g_status;
        AppearanceTables g_tables;
        std::once_flag g_loadOnce;

        /// Whether the store reads without `entry`. The generated definition says so for the optional tables (the
        /// links between choices, the conversions, the NPC options and the other element targets: a set without them
        /// builds recipes as before). ChrRaces is `required` there, but the store takes it as optional too: it only
        /// names a race's bit for a requirement (PlayableRaceBit), and without it a race of 32 or less has the bit
        /// race - 1, a higher one none.
        bool Optional(const catalog::Entry& entry)
        {
            return !entry.definition->required || &entry == &catalog::kChrRaces;
        }

        bool LoadTables()
        {
            AppearanceTables& t = g_tables;
            StoreStatus& s = g_status;
            const struct
            {
                const catalog::Entry* entry;
                catalog::Held* table;
                uint32_t* rows;
            } loads[] = {
                { &catalog::kChrRaceXChrModel, &t.raceModel, &s.raceModels },
                { &catalog::kChrModel, &t.chrModel, &s.chrModels },
                { &catalog::kChrCustomizationOption, &t.option, &s.options },
                { &catalog::kChrCustomizationChoice, &t.choice, &s.choices },
                { &catalog::kChrCustomizationElement, &t.element, &s.elements },
                { &catalog::kChrCustomizationGeoset, &t.geoset, &s.geosets },
                { &catalog::kChrCustomizationSkinnedModel, &t.skinnedModel, &s.skinnedModels },
                { &catalog::kChrCustomizationMaterial, &t.material, &s.materials },
                { &catalog::kChrModelTextureLayer, &t.textureLayer, &s.textureLayers },
                { &catalog::kCreatureDisplayInfo, &t.displayInfo, &s.displayInfos },
                { &catalog::kCreatureModelData, &t.modelData, &s.modelData },
                { &catalog::kCreatureDisplayInfoGeosetData, &t.creatureGeoset, &s.creatureGeosets },
                { &catalog::kCharComponentTextureLayouts, &t.textureLayout, &s.textureLayouts },
                { &catalog::kCharComponentTextureSections, &t.textureSection, &s.textureSections },
                { &catalog::kChrCustomizationReq, &t.req, &s.reqs },
                { &catalog::kChrCustomizationReqChoice, &t.reqChoice, &s.reqChoices },
                { &catalog::kChrCustomizationConversion, &t.conversion, &s.conversions },
                { &catalog::kCreatureDisplayInfoOption, &t.displayOption, &s.displayOptions },
                { &catalog::kChrCustomizationBoneSet, &t.boneSet, &s.boneSets },
                { &catalog::kChrCustItemGeoModify, &t.itemGeoModify, &s.itemGeoModifies },
                { &catalog::kChrCustomizationCondModel, &t.condModel, &s.condModels },
                { &catalog::kChrRaces, &t.races, &s.races },
            };

            bool allOk = true;
            for (const auto& load : loads)
            {
                std::string tableError;
                *load.table = catalog::Hold(*load.entry, &tableError);
                if (*load.table)
                {
                    *load.rows = static_cast<uint32_t>(load.table->Get()->Rows().size());
                    continue;
                }
                // An optional table missing leaves its links out (logged), the recipes still built.
                if (Optional(*load.entry))
                {
                    Log::Info("appearance: {} not read ({}): built without it", std::string(load.entry->definition->name).c_str(),
                              tableError.c_str());
                    continue;
                }
                allOk = false;
                if (!s.error.empty()) s.error += " | ";
                s.error += std::string(load.entry->definition->name) + ": " + tableError;
            }
            // The store refuses the set: it keeps none of it.
            if (!allOk)
                for (const auto& load : loads) load.table->Reset();
            return allOk;
        }

        /// Ties on OrderIndex break on row id, so an index means the same row every run.
        void SortByOrderIndex(RowIndex& index, const Table& table)
        {
            const size_t order = table.FieldIndex("OrderIndex");
            for (auto& [key, rows] : index)
                std::sort(rows.begin(), rows.end(), [&table, order](const wdc5::Row* a, const wdc5::Row* b) {
                    const uint32_t oa = table.Value(*a, order);
                    const uint32_t ob = table.Value(*b, order);
                    return oa != ob ? oa < ob : a->id < b->id;
                });
        }

        void BuildIndexes()
        {
            AppearanceTables& t = g_tables;
            for (const wdc5::Row& row : t.raceModel->Rows())
                t.modelByRaceSex[RaceSexKey(t.raceModel->Value(row, "ChrRacesID"), t.raceModel->Value(row, "Sex"))] =
                    t.raceModel->Value(row, "ChrModelID");
            for (const wdc5::Row& row : t.element->Rows())
                t.elementsByChoice[t.element->Value(row, "ChrCustomizationChoiceID")].push_back(&row);
            for (const wdc5::Row& row : t.textureLayer->Rows()) t.layersByLayout[row.parentId].push_back(&row);
            for (const wdc5::Row& row : t.creatureGeoset->Rows()) t.geosetsByDisplay[row.parentId].push_back(&row);
            // Filed under the layout the section states (CharComponentTextureLayoutID), its relationship parent when it
            // states none.
            for (const wdc5::Row& row : t.textureSection->Rows())
            {
                const uint32_t layout = t.textureSection->Value(row, "CharComponentTextureLayoutID");
                t.sectionsByLayout[layout ? layout : row.parentId].push_back(&row);
            }

            for (const wdc5::Row& row : t.option->Rows())
                t.optionsByModel[t.option->Value(row, "ChrModelID")].push_back(&row);
            for (const wdc5::Row& row : t.choice->Rows())
                t.choicesByOption[t.choice->Value(row, "ChrCustomizationOptionID")].push_back(&row);
            SortByOrderIndex(t.optionsByModel, *t.option);
            SortByOrderIndex(t.choicesByOption, *t.choice);

            for (const wdc5::Row& row : t.reqChoice->Rows())
                t.reqChoicesByReq[row.parentId].push_back(t.reqChoice->Value(row, "ChrCustomizationChoiceID"));
            for (const wdc5::Row& row : t.conversion->Rows())
                t.conversionsByKey[ConversionKey(t.conversion->Value(row, "ChrRacesID"), t.conversion->Value(row, "Sex"),
                                                 t.conversion->Value(row, "OptionID"), t.conversion->Value(row, "Data"))]
                    .push_back(&row);
            // An extra row's choices in row order (the table's own order: one row per option of the look). The extra
            // row (CreatureDisplayInfoExtraID) is the row's relationship parent, read as its parent id.
            std::vector<const wdc5::Row*> options;
            for (const wdc5::Row& row : t.displayOption->Rows()) options.push_back(&row);
            std::sort(options.begin(), options.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            for (const wdc5::Row* row : options)
                if (row->parentId)
                    t.choicesByExtra[row->parentId].push_back(t.displayOption->Value(*row, "ChrCustomizationChoiceID"));
            // A ChrModel drawn by a display (ChrModel.DisplayID) is drawn by every display of that display's model.
            for (const wdc5::Row& row : t.raceModel->Rows())
            {
                const uint32_t chrModel = t.raceModel->Value(row, "ChrModelID");
                const wdc5::Row* model = t.chrModel->Find(chrModel);
                const wdc5::Row* display = model ? t.displayInfo->Find(t.chrModel->Value(*model, "DisplayID")) : nullptr;
                if (!display) continue;
                t.chrModelByCreatureModel[t.displayInfo->Value(*display, "ModelID")] = {
                    chrModel, t.raceModel->Value(row, "ChrRacesID"), t.raceModel->Value(row, "Sex")};
            }
        }

        /// The requirement rows and the option and choice columns the rule reads (Rules.cpp), as a server loads the
        /// same tables: a required choice whose choice or requirement has no row is left out, the others grouped by
        /// the option of the needed choice, in row order.
        void BuildRules()
        {
            AppearanceTables& t = g_tables;
            for (const wdc5::Row& row : t.req->Rows())
            {
                ReqRule& rule = t.reqRules[row.id];
                rule.reqType = t.req->Value(row, "ReqType");
                rule.classMask = t.req->Value(row, "ClassMask");
                rule.raceMask = static_cast<uint64_t>(t.req->Value(row, "RaceMasks", 0)) |
                                static_cast<uint64_t>(t.req->Value(row, "RaceMasks", 1)) << 32;
                rule.earned = t.req->Value(row, "ReqAchievementID") || t.req->Value(row, "ReqQuestID") ||
                              t.req->Value(row, "ReqItemModifiedAppearanceID");
            }
            for (const wdc5::Row& row : t.option->Rows())
                t.optionRules[row.id] = {t.option->Value(row, "ChrModelID"), t.option->Value(row, "Requirement")};
            for (const wdc5::Row& row : t.choice->Rows())
                if (const uint32_t option = t.choice->Value(row, "ChrCustomizationOptionID"); t.optionRules.count(option))
                    t.choiceRules[row.id] = {option, t.choice->Value(row, "ChrCustomizationReqID")};

            std::vector<const wdc5::Row*> needs;
            for (const wdc5::Row& row : t.reqChoice->Rows()) needs.push_back(&row);
            std::sort(needs.begin(), needs.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            for (const wdc5::Row* row : needs)
            {
                const auto choice = t.choiceRules.find(t.reqChoice->Value(*row, "ChrCustomizationChoiceID"));
                const auto rule = t.reqRules.find(row->parentId);
                if (choice == t.choiceRules.end() || rule == t.reqRules.end()) continue;
                auto& groups = rule->second.needs;
                auto group = std::find_if(groups.begin(), groups.end(),
                                          [&](const ReqRule::Need& n) { return n.optionId == choice->second.option; });
                if (group == groups.end()) group = groups.insert(groups.end(), {choice->second.option, {}});
                group->choices.push_back(choice->first);
            }

            for (const wdc5::Row& row : t.races->Rows())
                if (const uint32_t bit = t.races->Value(row, "PlayableRaceBit"); bit < 32)
                    t.raceBits[row.id] = static_cast<uint8_t>(bit);

            uint32_t notForPlayers = 0, earned = 0, needing = 0, groups = 0;
            for (const auto& [id, rule] : t.reqRules)
            {
                notForPlayers += !(rule.reqType & 1);
                earned += rule.earned;
                needing += !rule.needs.empty();
                groups += static_cast<uint32_t>(rule.needs.size());
            }
            // What is to be earned refuses unless everything is unlocked (Rules.cpp, RequirementRule: SetUnlockAll
            // accepts before the class, race and earned conditions are read).
            Log::Info("appearance: who may take a choice: {} requirement(s), {} without the player bit of ReqType (refused)"
                      " and {} of an achievement, a quest or an item ({}), {} that need a choice of {} option(s) in all; the race"
                      " bit of {} race(s) read from ChrRaces",
                      static_cast<unsigned>(t.reqRules.size()), notForPlayers, earned,
                      UnlockAll() ? "open: setting CustomizationUnlockAll" : "refused", needing, groups,
                      static_cast<unsigned>(t.raceBits.size()));
        }

        void Load()
        {
            const Stopwatch watch;
            const bool ok = LoadTables();
            g_status.loaded = ok;
            g_status.failed = !ok;
            if (!ok)
            {
                Log::Warn("appearance: {}", g_status.error.c_str());
                return;
            }

            BuildIndexes();
            BuildRules();
            Log::Info("appearance: {} chr model(s) over {} race/sex pair(s), {} option(s) and"
                     " {} choice(s) expanding to {} element(s), {} creature display(s) |"
                     " {} sheet layout(s) tiled by {} section(s) | {} requirement(s) naming {} choice(s),"
                     " {} conversion(s) of the client's appearance bytes | {} display option(s) over {} extra row(s) |"
                     " {} bone set(s), {} item geoset change(s), {} conditional model(s); read, decoded and indexed in"
                     " {:.2f} ms",
                     g_status.chrModels, static_cast<unsigned>(g_tables.modelByRaceSex.size()), g_status.options,
                     g_status.choices, g_status.elements, g_status.displayInfos, g_status.textureLayouts,
                     g_status.textureSections, g_status.reqs, g_status.reqChoices, g_status.conversions,
                     g_status.displayOptions, static_cast<unsigned>(g_tables.choicesByExtra.size()), g_status.boneSets,
                     g_status.itemGeoModifies, g_status.condModels, watch.Ms());
        }
    }

    const StoreStatus& Status()
    {
        LoadedTables();
        return g_status;
    }

    const AppearanceTables* LoadedTables()
    {
        // An exception out of the load (memory running out while indexing) marks the tables failed, once: left to
        // std::call_once it would run the load again at each call and throw at the caller.
        std::call_once(g_loadOnce, [] {
            guard::Contained(Load, [](const char* what) {
                g_status.loaded = false;
                g_status.failed = true;
                Log::Warn("appearance: the character tables are refused ({})", what);
            });
        });
        return g_status.loaded ? &g_tables : nullptr;
    }
}
