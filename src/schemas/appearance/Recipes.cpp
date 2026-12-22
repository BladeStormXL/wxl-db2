// SPDX-License-Identifier: GPL-3.0-or-later
// Building a recipe: a character from its race, sex and choices, a creature from its display entry.

#include "AppearanceTables.hpp"
#include "Rules.hpp"

#include <algorithm>
#include <vector>

namespace wxl_db2::appearance
{
    namespace
    {
        constexpr uint32_t kGeosetGroupStride = 100;

        /// A geoset group and value as the one id a submesh carries.
        constexpr uint16_t GeosetId(uint32_t group, uint32_t value)
        {
            return static_cast<uint16_t>(group * kGeosetGroupStride + value);
        }

        uint32_t ModelFileFromDisplay(const AppearanceTables& t, uint32_t displayId)
        {
            const wdc5::Row* display = t.displayInfo->Find(displayId);
            if (!display) return 0;
            const wdc5::Row* model = t.modelData->Find(t.displayInfo->Value(*display, "ModelID"));
            return model ? t.modelData->Value(*model, "FileDataID") : 0;
        }

        void AddMaterialLayers(const AppearanceTables& t, uint32_t materialId, uint32_t layoutId, Recipe& out)
        {
            const wdc5::Row* material = t.material->Find(materialId);
            if (!material) return;
            const RowList* layers = RowsOf(t.layersByLayout, layoutId);
            if (!layers) return;

            const uint32_t target = t.material->Value(*material, "ChrModelTextureTargetID");
            const uint32_t resource = t.material->Value(*material, "MaterialResourcesID");
            for (const wdc5::Row* layer : *layers)
            {
                if (t.textureLayer->Value(*layer, "ChrModelTextureTargetID") != target) continue;
                out.layers.push_back({
                    t.textureLayer->Value(*layer, "TextureType"),
                    t.textureLayer->Value(*layer, "Layer"),
                    t.textureLayer->Value(*layer, "BlendMode"),
                    t.textureLayer->Value(*layer, "TextureSectionTypeBitMask"),
                    resource,
                });
            }
        }

        bool Contains(const uint32_t* ids, uint32_t count, uint32_t id) { return std::find(ids, ids + count, id) != ids + count; }

        /// The texture target a material paints (ChrCustomizationMaterial.ChrModelTextureTargetID), 0 without its row.
        uint32_t MaterialTarget(const AppearanceTables& t, uint32_t materialId)
        {
            const wdc5::Row* material = t.material->Find(materialId);
            return material ? t.material->Value(*material, "ChrModelTextureTargetID") : 0;
        }

        /// What one choice adds. An element naming a related choice applies only when that choice is
        /// taken too (a hair style lists one element per hair colour).
        ///
        /// Everything unlocked (SetUnlockAll) opens pairs the tables never meet: a demon hunter's blindfold (blood elf
        /// option 118, night elf 48) attaches its model (ChrCustomizationSkinnedModel 41..51: models 7760202..7760205)
        /// whatever the eyes, but the texture of that model's slot of type 9 (texture target 40) is a material of one of
        /// the demon hunter's eye colours alone (elements related to choices 7641 and 62819 of option 571, ClassMask
        /// 2048): with another eye colour the slot stays unbound and the blindfold is drawn white. There, a choice that
        /// attaches a model and whose material of a target waits on related choices none of which is taken takes the
        /// material of the first of those elements (lowest element id: the fel green eyes' 104984). Only then: a tattoo
        /// colour (option 46) also waits on its tattoos, and painting one the character did not choose would be wrong.
        void AddChoice(const AppearanceTables& t, uint32_t choiceId, uint32_t layoutId, const uint32_t* selected,
                       uint32_t selectedCount, Recipe& out)
        {
            const RowList* elements = RowsOf(t.elementsByChoice, choiceId);
            if (!elements) return;

            bool attached = false;
            std::vector<uint32_t> painted;               ///< the targets this choice's applied materials paint
            std::vector<const wdc5::Row*> waiting;       ///< material elements of a related choice not taken
            for (const wdc5::Row* element : *elements)
            {
                const uint32_t needs = t.element->Value(*element, "RelatedChrCustomizationChoiceID");
                if (needs && !Contains(selected, selectedCount, needs))
                {
                    if (UnlockAll() && t.element->Value(*element, "ChrCustomizationMaterialID")) waiting.push_back(element);
                    continue;
                }

                if (const uint32_t id = t.element->Value(*element, "ChrCustomizationGeosetID"))
                    if (const wdc5::Row* geoset = t.geoset->Find(id))
                        out.geosets.push_back(GeosetId(t.geoset->Value(*geoset, "GeosetType"), t.geoset->Value(*geoset, "GeosetID")));
                if (const uint32_t id = t.element->Value(*element, "ChrCustomizationSkinnedModelID"))
                    if (const wdc5::Row* skinned = t.skinnedModel->Find(id))
                    {
                        attached = true;
                        out.attached.push_back({
                            t.skinnedModel->Value(*skinned, "CollectionsFileDataID"),
                            GeosetId(t.skinnedModel->Value(*skinned, "GeosetType"), t.skinnedModel->Value(*skinned, "GeosetID")),
                        });
                    }
                if (const uint32_t id = t.element->Value(*element, "ChrCustomizationMaterialID"))
                {
                    painted.push_back(MaterialTarget(t, id));
                    AddMaterialLayers(t, id, layoutId, out);
                }
            }

            if (!attached || waiting.empty()) return;
            std::sort(waiting.begin(), waiting.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            for (const wdc5::Row* element : waiting)
            {
                const uint32_t id = t.element->Value(*element, "ChrCustomizationMaterialID");
                const uint32_t target = MaterialTarget(t, id);
                if (std::find(painted.begin(), painted.end(), target) != painted.end()) continue;
                painted.push_back(target);
                AddMaterialLayers(t, id, layoutId, out);
            }
        }
    }

    bool BuildForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount,
                           Recipe& out)
    {
        out.Clear();
        const AppearanceTables* t = LoadedTables();
        if (!t) return false;
        const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
        if (pair == t->modelByRaceSex.end()) return false;
        const wdc5::Row* model = t->chrModel->Find(pair->second);
        if (!model) return false;

        out.skeletonFileDataId = t->chrModel->Value(*model, "SkeletonFileDataID");
        out.textureLayoutId = t->chrModel->Value(*model, "CharComponentTextureLayoutID");
        out.modelFileDataId = ModelFileFromDisplay(*t, t->chrModel->Value(*model, "DisplayID"));
        for (uint32_t i = 0; i < choiceCount; ++i) AddChoice(*t, choiceIds[i], out.textureLayoutId, choiceIds, choiceCount, out);

        // The geosets the chosen options govern: every geoset a choice of theirs names (an option decides its whole
        // group of geosets, the ones its other choices would show included).
        for (uint32_t i = 0; i < choiceCount; ++i)
        {
            const wdc5::Row* choice = t->choice->Find(choiceIds[i]);
            const RowList* siblings = choice ? RowsOf(t->choicesByOption, t->choice->Value(*choice, "ChrCustomizationOptionID")) : nullptr;
            for (const wdc5::Row* sibling : siblings ? *siblings : RowList{})
                if (const RowList* elements = RowsOf(t->elementsByChoice, sibling->id))
                    for (const wdc5::Row* element : *elements)
                        if (const uint32_t id = t->element->Value(*element, "ChrCustomizationGeosetID"))
                            if (const wdc5::Row* geoset = t->geoset->Find(id))
                                out.governed.push_back(GeosetId(t->geoset->Value(*geoset, "GeosetType"), t->geoset->Value(*geoset, "GeosetID")));
        }
        std::sort(out.governed.begin(), out.governed.end());
        out.governed.erase(std::unique(out.governed.begin(), out.governed.end()), out.governed.end());

        std::stable_sort(out.layers.begin(), out.layers.end(),
                         [](const WXL_TextureLayer& a, const WXL_TextureLayer& b) { return a.layer < b.layer; });
        return out.modelFileDataId != 0;
    }

    bool ExtrasForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount, Extras& out)
    {
        out.Clear();
        const AppearanceTables* t = LoadedTables();
        if (!t) return false;
        const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
        if (pair == t->modelByRaceSex.end() || !t->chrModel->Find(pair->second)) return false;

        // The element's targets in the order of WXL_ELEMENT_*.
        static constexpr const char* kTargets[WXL_ELEMENT_KINDS] = {
            "ChrCustomizationGeosetID",      "ChrCustomizationSkinnedModelID", "ChrCustomizationMaterialID",
            "ChrCustomizationBoneSetID",     "ChrCustomizationCondModelID",    "ChrCustomizationDisplayInfoID",
            "ChrCustItemGeoModifyID",        "ChrCustomizationVoiceID",        "AnimKitID",
            "ParticleColorID",               "ChrCustGeoComponentLinkID",
        };
        for (uint32_t i = 0; i < choiceCount; ++i)
        {
            const RowList* elements = RowsOf(t->elementsByChoice, choiceIds[i]);
            if (!elements) continue;
            for (const wdc5::Row* element : *elements)
            {
                // As the recipe takes it: an element of a related choice applies only with that choice.
                const uint32_t needs = t->element->Value(*element, "RelatedChrCustomizationChoiceID");
                if (needs && !Contains(choiceIds, choiceCount, needs)) continue;
                for (uint32_t kind = 0; kind < WXL_ELEMENT_KINDS; ++kind)
                    if (t->element->Value(*element, kTargets[kind])) ++out.elements[kind];

                if (const uint32_t id = t->element->Value(*element, "ChrCustomizationBoneSetID"))
                {
                    if (const wdc5::Row* set = t->boneSet->Find(id))
                        out.boneSets.push_back({t->boneSet->Value(*set, "BoneFileDataID"), t->boneSet->Value(*set, "ModelFileDataID"),
                                                choiceIds[i]});
                    else
                        ++out.missingRows;
                }
                if (const uint32_t id = t->element->Value(*element, "ChrCustItemGeoModifyID"))
                {
                    if (const wdc5::Row* change = t->itemGeoModify->Find(id))
                        out.itemGeoModifies.push_back({t->itemGeoModify->Value(*change, "GeosetType"),
                                                       t->itemGeoModify->Value(*change, "Original"),
                                                       t->itemGeoModify->Value(*change, "Override")});
                    else
                        ++out.missingRows;
                }
                if (const uint32_t id = t->element->Value(*element, "ChrCustomizationCondModelID"))
                {
                    const wdc5::Row* cond = t->condModel->Find(id);
                    if (cond && !out.condModelCreatureModelDataId)
                    {
                        out.condModelCreatureModelDataId = t->condModel->Value(*cond, "CreatureModelDataID");
                        const wdc5::Row* model = t->modelData->Find(out.condModelCreatureModelDataId);
                        out.condModelFileDataId = model ? t->modelData->Value(*model, "FileDataID") : 0;
                    }
                    else if (!cond)
                        ++out.missingRows;
                }
            }
        }
        return true;
    }

    bool BuildForCreature(uint32_t creatureDisplayInfoId, Recipe& out)
    {
        out.Clear();
        const AppearanceTables* t = LoadedTables();
        if (!t) return false;
        out.modelFileDataId = ModelFileFromDisplay(*t, creatureDisplayInfoId);
        if (!out.modelFileDataId) return false;

        // A display's geosets count when its model has geoset data (CreatureModelData.CreatureGeosetDataID); each row
        // shows group GeosetIndex + 1 at GeosetValue (wowdev M2/.skin "Creature Geoset Data Example", the retail
        // ApplyMonsterGeosets: mesh 100 * (GeosetIndex + 1) + GeosetValue). Display 122080 (gnoll2.m2): indexes 0..12
        // over the model's groups 1..13, 605 for index 5 value 5 where the model has 602..605.
        const wdc5::Row* display = t->displayInfo->Find(creatureDisplayInfoId);
        const wdc5::Row* model = display ? t->modelData->Find(t->displayInfo->Value(*display, "ModelID")) : nullptr;
        if (!model || !t->modelData->Value(*model, "CreatureGeosetDataID")) return true;
        if (const RowList* geosets = RowsOf(t->geosetsByDisplay, creatureDisplayInfoId))
            for (const wdc5::Row* row : *geosets)
                out.geosets.push_back(GeosetId(t->creatureGeoset->Value(*row, "GeosetIndex") + 1,
                                               t->creatureGeoset->Value(*row, "GeosetValue")));
        return true;
    }
}
