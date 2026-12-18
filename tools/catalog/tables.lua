-- SPDX-License-Identifier: GPL-3.0-or-later
-- The catalogue: every table once, with its id at the wxl.db2 entry point. An id never changes and is never reused
-- (a table that leaves keeps its number retired); a new table takes the next number. Each table has its map in
-- maps/<Table>.lua.
return {
    { id = 1, table = "ChrRaces" },
    { id = 2, table = "TextureFileData" },
    { id = 3, table = "SoundKit" },

    -- Appearance (schemas/appearance, tables/RaceTables.cpp).
    { id = 4, table = "ChrRaceXChrModel" },
    { id = 5, table = "ChrModel" },
    { id = 6, table = "ChrCustomizationOption" },
    { id = 7, table = "ChrCustomizationChoice" },
    { id = 8, table = "ChrCustomizationElement" },
    { id = 9, table = "ChrCustomizationGeoset" },
    { id = 10, table = "ChrCustomizationSkinnedModel" },
    { id = 11, table = "ChrCustomizationMaterial" },
    { id = 12, table = "CharComponentTextureLayouts" },
    { id = 13, table = "ChrModelTextureLayer" },
    { id = 14, table = "CharComponentTextureSections" },
    { id = 15, table = "CreatureDisplayInfo" },
    { id = 16, table = "CreatureModelData" },
    { id = 17, table = "CreatureDisplayInfoGeosetData" },
    { id = 18, table = "ChrCustomizationReq" },
    { id = 19, table = "ChrCustomizationReqChoice" },
    { id = 20, table = "ChrCustomizationConversion" },
    { id = 21, table = "CreatureDisplayInfoOption" },
    { id = 22, table = "ChrCustomizationBoneSet" },
    { id = 23, table = "ChrCustItemGeoModify" },
    { id = 24, table = "ChrCustomizationCondModel" },

    -- Client tables joined to retail rows (tables/RaceClassTables.cpp, tables/ParticleColorTables.cpp).
    { id = 25, table = "CharBaseInfo" },
    { id = 26, table = "ParticleColor" },

    -- Models (schemas/model).
    { id = 27, table = "ModelFileData" },

    -- Light (schemas/light).
    { id = 28, table = "Light" },
    { id = 29, table = "LightData" },
    { id = 30, table = "LightParams" },
    { id = 31, table = "LightSkybox" },
    { id = 32, table = "ZoneLight" },
    { id = 33, table = "ZoneLightPoint" },

    -- Sound (schemas/sound).
    { id = 34, table = "SoundKitEntry" },

    -- Spell visuals (schemas/spellvisual).
    { id = 35, table = "SpellVisual" },
    { id = 36, table = "SpellVisualEvent" },
    { id = 37, table = "SpellVisualKit" },
    { id = 38, table = "SpellVisualKitEffect" },
    { id = 39, table = "SpellVisualKitModelAttach" },
    { id = 40, table = "SpellVisualEffectName" },
    { id = 41, table = "SpellVisualAnim" },
    { id = 42, table = "SpellVisualMissile" },
    { id = 43, table = "AnimKitSegment" },
    { id = 44, table = "AnimationData" },
    { id = 45, table = "Positioner" },
    { id = 46, table = "PositionerState" },
    { id = 47, table = "PositionerStateEntry" },

    -- Item visuals (schemas/itemvisual).
    { id = 48, table = "ItemVisuals" },
    { id = 49, table = "SpellItemEnchantment" },

    -- Interface (atlases, model scenes, character creation, vehicle bars).
    { id = 50, table = "UiTextureAtlas" },
    { id = 51, table = "UiTextureAtlasMember" },
    { id = 52, table = "UiTextureAtlasElement" },
    { id = 53, table = "UiTextureAtlasElementSliceData" },
    { id = 54, table = "UiTextureKit" },
    { id = 55, table = "UiCanvas" },
    { id = 56, table = "ManifestInterfaceData" },
    { id = 57, table = "UiModelScene" },
    { id = 58, table = "UiModelSceneActor" },
    { id = 59, table = "UiModelSceneActorDisplay" },
    { id = 60, table = "UiModelSceneCamera" },
    { id = 61, table = "ChrCustomizationCategory" },
    { id = 62, table = "ChrClasses" },
    { id = 63, table = "ChrRacesCreateScreenIcon" },
    { id = 64, table = "OverrideSpellData" },
    { id = 65, table = "UnitPowerBar" },
    { id = 66, table = "CharStartKit" },

    -- Talents and spells (the trait system, the specializations, the spells the talents name).
    { id = 67, table = "TraitTree" },
    { id = 68, table = "TraitNode" },
    { id = 69, table = "TraitNodeEntry" },
    { id = 70, table = "TraitDefinition" },
    { id = 71, table = "TraitEdge" },
    { id = 72, table = "TraitCond" },
    { id = 73, table = "TraitCost" },
    { id = 74, table = "TraitCurrency" },
    { id = 75, table = "TraitCurrencySource" },
    { id = 76, table = "TraitNodeGroup" },
    { id = 77, table = "TraitNodeGroupXTraitCond" },
    { id = 78, table = "TraitNodeGroupXTraitCost" },
    { id = 79, table = "TraitNodeGroupXTraitNode" },
    { id = 80, table = "TraitNodeXTraitCond" },
    { id = 81, table = "TraitNodeXTraitCost" },
    { id = 82, table = "TraitNodeXTraitNodeEntry" },
    { id = 83, table = "TraitNodeEntryXTraitCond" },
    { id = 84, table = "TraitNodeEntryXTraitCost" },
    { id = 85, table = "TraitSubTree" },
    { id = 86, table = "TraitSystem" },
    { id = 87, table = "TraitTreeLoadout" },
    { id = 88, table = "TraitTreeLoadoutEntry" },
    { id = 89, table = "TraitTreeXTraitCost" },
    { id = 90, table = "TraitTreeXTraitCurrency" },
    { id = 91, table = "TraitDefinitionEffectPoints" },
    { id = 92, table = "SkillLineXTraitTree" },
    { id = 93, table = "SpecSetMember" },
    { id = 94, table = "ChrSpecialization" },
    { id = 95, table = "SpellName" },
    { id = 96, table = "SpellMisc" },
    { id = 97, table = "Spell" },

    -- Character creation scene: its class kits, bone sets, positioners and targeting sequences, and the starting outfit
    -- (CharacterLoadout, CharacterLoadoutItem, Item).
    { id = 98, table = "SpellProceduralEffect" },
    { id = 99, table = "CharacterLoadout" },
    { id = 100, table = "CharacterLoadoutItem" },
    { id = 101, table = "Item" },
    { id = 102, table = "SoundKitAdvanced" },
    { id = 103, table = "AnimKitConfigBoneSet" },
    { id = 104, table = "AnimKitBoneSet" },
    { id = 105, table = "AnimKitPriority" },
    { id = 106, table = "TransformMatrix" },
    { id = 107, table = "ChrCreateClassAnimTarget" },
    { id = 108, table = "ChrCreateClassAnimTargetInfo" },

    -- Model rendering: the wind (WindSettings to BoneWindModifierModel), the worn items' retail appearance
    -- (ItemModifiedAppearance to HelmetGeosetData) and the emotes' kits.
    { id = 109, table = "WindSettings" },
    { id = 110, table = "Weather" },
    { id = 111, table = "AreaTable" },
    { id = 112, table = "BoneWindModifiers" },
    { id = 113, table = "BoneWindModifierModel" },
    { id = 114, table = "ItemModifiedAppearance" },
    { id = 115, table = "ItemAppearance" },
    { id = 116, table = "ItemDisplayInfo" },
    { id = 117, table = "ItemDisplayInfoMaterialRes" },
    { id = 118, table = "ItemDisplayInfoModelMatRes" },
    { id = 119, table = "ComponentTextureFileData" },
    { id = 120, table = "ComponentModelFileData" },
    { id = 121, table = "HelmetGeosetData" },
    { id = 122, table = "Emotes" },

    -- Terrain, water and loading screens: sound emitters, liquids, footstep sprays, loading screens.
    { id = 123, table = "SoundEmitters" },
    { id = 124, table = "SoundEmitterPillPoints" },
    { id = 125, table = "LiquidObject" },
    { id = 126, table = "LoadingScreens" },
    { id = 127, table = "LoadingScreenSkin" },
    { id = 128, table = "TerrainType" },
    { id = 129, table = "LiquidType" },

    -- Interface colours: the named colours of C_UIColor.GetColors and <Color color="..."/> (wxl-interface-extended).
    { id = 130, table = "GlobalColor" },
}
