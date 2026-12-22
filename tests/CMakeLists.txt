# SPDX-License-Identifier: GPL-3.0-or-later
# ctest: the replaced table loads beside Wow.exe's own (skipped without $WXL_WOW_EXE), retail files against an
# independent reader (corpus, skipped without its folders), and the committed bindings against their definitions.

set(WXL_DB2_STOCK_DBC "$ENV{WXL_DB2_STOCK_DBC}" CACHE PATH "A folder of the client's LiquidType/LiquidMaterial .dbc copies")
set(WXL_DB2_DIR "$ENV{WXL_DB2_DIR}" CACHE PATH "A folder holding dbfilesclient\\ of a newer client")
set(WXL_DB2_ORACLE "$ENV{WXL_DB2_ORACLE}" CACHE PATH "The independent reader's dump of the retail liquid tables")
set(WXL_DBD_DIR "$ENV{WXL_DBD_DIR}" CACHE PATH "The table definitions (.dbd) the bindings were written from")
# The SDK's offsets headers (wxl/offsets/<Rec>.hpp), which give the client records the bindings fill. WarcraftXL_DIR is
# <prefix>/lib/cmake/WarcraftXL, the headers are in <prefix>/include.
get_filename_component(WXL_SDK_PREFIX "${WarcraftXL_DIR}/../../.." ABSOLUTE)
find_path(WXL_SDK_INCLUDE wxl/offsets/LightRec.hpp HINTS "${WXL_SDK_PREFIX}/include")

wxl_add_stock_test(wxl-db2-liquid-stock SOURCES LiquidStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-liquid-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-liquid-stock PROPERTIES ENVIRONMENT "WXL_DB2_STOCK_DBC=${WXL_DB2_STOCK_DBC}")

# The wrapped loads on a truncated or damaged DB2, on the stock image: the file refused with its line, the client's own
# table as Wow.exe loads it, no allocation the client could not give (it exits on one), no exception out of the load;
# memory running out at each allocation of the particle colour join, none escaping it.
wxl_add_stock_test(wxl-db2-harden-native SOURCES HardenNativeTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-harden-native PRIVATE "${PROJECT_SOURCE_DIR}/src")

wxl_add_stock_test(wxl-db2-liquid-bindings SOURCES LiquidBindingsTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-liquid-bindings PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-liquid-bindings PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_DIR=${WXL_DB2_DIR};WXL_DB2_ORACLE=${WXL_DB2_ORACLE};WXL_DB2_STOCK_DBC=${WXL_DB2_STOCK_DBC}")

find_program(WXL_LUAJIT NAMES luajit luajit-2.1)
if(WXL_LUAJIT)
    add_test(NAME wxl-db2-bindings COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/bindings/check.lua" "${PROJECT_SOURCE_DIR}")
    # Empty when find_path found nothing, so the check is skipped rather than run on a missing folder.
    set(WXL_SDK_INCLUDE_ENV "")
    if(WXL_SDK_INCLUDE)
        set(WXL_SDK_INCLUDE_ENV "${WXL_SDK_INCLUDE}")
    endif()
    set_tests_properties(wxl-db2-bindings PROPERTIES SKIP_RETURN_CODE 77
        ENVIRONMENT "WXL_DBD_DIR=${WXL_DBD_DIR};WXL_DB2_DIR=${WXL_DB2_DIR};WXL_SDK_INCLUDE=${WXL_SDK_INCLUDE_ENV}")
    # The binding writer on its fixture: the SDK header reader and a column filling a list of fields.
    add_test(NAME wxl-db2-bindings-tool COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/bindings/tests/test.lua")
    # The catalogue generator on its fixture (its outputs, the maps it refuses, gen.lua's command line and the map files),
    # and the committed catalogue (src/catalog/gen here, wxl/db2 in the SDK's include folder) against the definitions
    # (skipped without them).
    add_test(NAME wxl-db2-catalog-outputs COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/catalog/tests/outputs.lua")
    add_test(NAME wxl-db2-catalog-refusals COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/catalog/tests/refusals.lua")
    add_test(NAME wxl-db2-catalog-inputs COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/catalog/tests/inputs.lua")
    add_test(NAME wxl-db2-catalog-check COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/catalog/check.lua" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(wxl-db2-catalog-check PROPERTIES SKIP_RETURN_CODE 77
        ENVIRONMENT "WXL_DBD_DIR=${WXL_DBD_DIR};WXL_SDK_INCLUDE=${WXL_SDK_INCLUDE_ENV}")
endif()

# The FileDataID packs on made-up listfiles: built, cached, reused by hash, rebuilt, ordered.
wxl_add_unit_test(wxl-db2-fdid-packs SOURCES FdidPacksTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" LINK wxl-db2-names)
# The FileDataID tables on files DB2Gen's writer made (luajit generates them at test time), merged and refused when
# malformed; WXL_FDID_EXPORT_DIR names a real export's DBFilesClient folder to read too (skipped without).
set(WXL_DB2GEN_DIR "$ENV{WXL_DB2GEN_DIR}" CACHE PATH "DB2Gen's folder (wdc1.lua)")
if(NOT WXL_DB2GEN_DIR)
    set(WXL_DB2GEN_DIR "${PROJECT_SOURCE_DIR}/../DB2Gen")
endif()
wxl_add_unit_test(wxl-db2-fdid-tables SOURCES FdidTablesTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" LINK wxl-db2-names)
if(WXL_LUAJIT AND EXISTS "${WXL_DB2GEN_DIR}/wdc1.lua")
    set(WXL_FDID_FIXTURES "${CMAKE_CURRENT_BINARY_DIR}/fdid-fixtures")
    file(MAKE_DIRECTORY "${WXL_FDID_FIXTURES}")
    add_test(NAME wxl-db2-fdid-fixtures COMMAND "${WXL_LUAJIT}" "${CMAKE_CURRENT_SOURCE_DIR}/fdid_fixtures.lua"
             "${WXL_DB2GEN_DIR}" "${WXL_FDID_FIXTURES}")
    set_tests_properties(wxl-db2-fdid-fixtures PROPERTIES FIXTURES_SETUP wxl-fdid-fixtures)
    set_tests_properties(wxl-db2-fdid-tables PROPERTIES FIXTURES_REQUIRED wxl-fdid-fixtures SKIP_RETURN_CODE 77
        ENVIRONMENT "WXL_FDID_FIXTURES=${WXL_FDID_FIXTURES};WXL_FDID_EXPORT_DIR=$ENV{WXL_FDID_EXPORT_DIR}")
else()
    set_tests_properties(wxl-db2-fdid-tables PROPERTIES SKIP_RETURN_CODE 77)
endif()
# The wxl.fdid table on the stock image: the packs' lookup order, the fallback name.
wxl_add_stock_test(wxl-db2-fdid-service SOURCES FdidServiceTest.cpp LINK wxl-db2-names)
target_include_directories(wxl-db2-fdid-service PRIVATE "${PROJECT_SOURCE_DIR}/src")

# The ground effect tables beside Wow.exe's own load (WXL_DB2_GROUND_DBC: the client's .dbc copies), and retail
# files against the independent reader (WXL_DB2_DIR, WXL_DB2_ORACLE; skipped without).
set(WXL_DB2_GROUND_DBC "$ENV{WXL_DB2_GROUND_DBC}" CACHE PATH "A folder of the client's GroundEffectTexture/Doodad .dbc copies")
wxl_add_stock_test(wxl-db2-ground-stock SOURCES GroundStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-ground-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-ground-stock PROPERTIES ENVIRONMENT "WXL_DB2_GROUND_DBC=${WXL_DB2_GROUND_DBC}")
set(WXL_DB2_PACK "$ENV{WXL_DB2_PACK}" CACHE PATH "A content pack folder holding DBFilesClient\\ (its converted .dbc files)")
wxl_add_stock_test(wxl-db2-ground-bindings SOURCES GroundBindingsTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-ground-bindings PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-ground-bindings PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_DIR=${WXL_DB2_DIR};WXL_DB2_ORACLE=${WXL_DB2_ORACLE};WXL_DB2_GROUND_DBC=${WXL_DB2_GROUND_DBC};WXL_DB2_PACK=${WXL_DB2_PACK}")

# The liquid tables of a reduced export (WXL_DB2_EXPORT_DIR: its DBFilesClient folder, narrower arrays than the retail
# file's) against the same ids of the full retail files (WXL_DB2_REFERENCE_DIR: a flat folder of them), alone and beside
# the client's own .dbc (WXL_DB2_STOCK_DBC); skipped without them.
wxl_add_stock_test(wxl-db2-liquid-export SOURCES LiquidExportTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-liquid-export PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-liquid-export PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_EXPORT_DIR=$ENV{WXL_DB2_EXPORT_DIR};WXL_DB2_REFERENCE_DIR=$ENV{WXL_DB2_REFERENCE_DIR};WXL_DB2_STOCK_DBC=${WXL_DB2_STOCK_DBC}")

# The sound tables beside Wow.exe's own loads (WXL_DB2_SOUND_DBC: the client's .dbc files, WXL_DB2_SOUND_DIR: the 12.1.7
# tables, full or a map's export; made-up files without them), the footstep caches' bounds, and the retail kits served
# through the client's own kit array (SI2::GetSoundKitDef replaced).
set(WXL_DB2_SOUND_SRC "${PROJECT_SOURCE_DIR}/src/schemas/sound/SoundKits.cpp" "${PROJECT_SOURCE_DIR}/src/schemas/sound/KitServer.cpp")
wxl_add_stock_test(wxl-db2-sound-stock SOURCES SoundStockTest.cpp ${WXL_DB2_SOUND_SRC} LINK wxl-db2-tables)
target_include_directories(wxl-db2-sound-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-sound-stock PROPERTIES
    ENVIRONMENT "WXL_DB2_SOUND_DBC=$ENV{WXL_DB2_SOUND_DBC};WXL_DB2_SOUND_DIR=$ENV{WXL_DB2_SOUND_DIR}")
# A retail kit as the client holds one: made-up tables, then map 2706's kits in WXL_DB2_SOUND_DIR (skipped without).
wxl_add_unit_test(wxl-db2-sound-kits SOURCES SoundKitTest.cpp "${PROJECT_SOURCE_DIR}/src/schemas/sound/SoundKits.cpp"
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
set_tests_properties(wxl-db2-sound-kits PROPERTIES ENVIRONMENT "WXL_DB2_SOUND_DIR=$ENV{WXL_DB2_SOUND_DIR}")

# The display tables and Emotes beside Wow.exe's own loads, on real files (WXL_DB2_DISPLAY_DBC: the client's .dbc files,
# WXL_DB2_DISPLAY_DIR: an export's dbfilesclient folder), and the added rows the client could not draw left out of the
# index; skipped without them.
wxl_add_stock_test(wxl-db2-display-stock SOURCES DisplayStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-display-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-display-stock PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_DISPLAY_DBC=$ENV{WXL_DB2_DISPLAY_DBC};WXL_DB2_DISPLAY_DIR=$ENV{WXL_DB2_DISPLAY_DIR}")
# The display check on tables made by the test: every extra row of a race ChrRaces lacks left out of the index (the
# client's own as the added ones), each race reported, the displays of those rows kept without one, and its cost.
wxl_add_unit_test(wxl-db2-display-races SOURCES DisplayRacesTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" LINK wxl-db2-tables)

# A character's choices and geosets on real tables (WXL_DB2_APPEARANCE_DIR: a folder holding DBFilesClient\ with the
# character tables, e.g. a deployment's db patch; skipped without): the client's appearance bytes by
# ChrCustomizationConversion, a class's choice, requirements between choices, the governed geosets.
file(GLOB WXL_DB2_APPEARANCE_SRC CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/schemas/appearance/*.cpp")
wxl_add_unit_test(wxl-db2-appearance-choices SOURCES AppearanceChoicesTest.cpp ${WXL_DB2_APPEARANCE_SRC}
    "${PROJECT_SOURCE_DIR}/src/table/Db2Table.cpp" "${PROJECT_SOURCE_DIR}/src/table/Db2TableFile.cpp"
    "${PROJECT_SOURCE_DIR}/src/io/ClientFile.cpp"
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
set_tests_properties(wxl-db2-appearance-choices PROPERTIES SKIP_RETURN_CODE 77
    ENVIRONMENT "WXL_DB2_APPEARANCE_DIR=$ENV{WXL_DB2_APPEARANCE_DIR}")

# Who may take a choice (wxl.appearance) on the same real tables (WXL_DB2_APPEARANCE_DIR; skipped without):
# the rule choice by choice, a list judged, filtered and completed, the five bytes read backwards, LegacyValues as
# before. WXL_DB2_RULES_OUT: a file for the rule's verdicts, to compare with a server's validation of the same tables;
# WXL_DB2_RULES_DOMAIN and WXL_DB2_RULES_MEASURE: appearance bytes, and a file for the count of their looks the rule refuses.
wxl_add_unit_test(wxl-db2-appearance-rules SOURCES AppearanceRulesTest.cpp AppearanceRulesLegacy.cpp
    AppearanceRulesMeasure.cpp AppearanceRulesSweeps.cpp ${WXL_DB2_APPEARANCE_SRC}
    "${PROJECT_SOURCE_DIR}/src/table/Db2Table.cpp" "${PROJECT_SOURCE_DIR}/src/table/Db2TableFile.cpp"
    "${PROJECT_SOURCE_DIR}/src/io/ClientFile.cpp"
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
set_tests_properties(wxl-db2-appearance-rules PROPERTIES SKIP_RETURN_CODE 77
    ENVIRONMENT "WXL_DB2_APPEARANCE_DIR=$ENV{WXL_DB2_APPEARANCE_DIR};WXL_DB2_RULES_OUT=$ENV{WXL_DB2_RULES_OUT};WXL_DB2_RULES_DOMAIN=$ENV{WXL_DB2_RULES_DOMAIN};WXL_DB2_RULES_MEASURE=$ENV{WXL_DB2_RULES_MEASURE}")

# The tables' texts in the client's locale (table/TableLocale.hpp): the locale's folder, the header's locale field, and on
# real files (WXL_DB2_LOCALE_EN, WXL_DB2_LOCALE_FR: an enUS and a frFR dbfilesclient folder with chrraces.db2; skipped
# without) a table read from DBFilesClient\frFR\ first, else the plain file.
# Prefetch's pieces (the catalogue's, behind wxl.db2): a file read on the calling thread and decoded on another reads as Table::Load reads it.
wxl_add_unit_test(wxl-db2-prefetch SOURCES PrefetchTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)

# The DB2 folder (io/Db2Folder.hpp): a table read from DB2FilesClient\ when the data holds it there, else from
# DBFilesClient\, the locale's file included, on made-up files.
wxl_add_unit_test(wxl-db2-folder SOURCES Db2FolderTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)

# The catalogue's core (src/catalog): its definitions validated as one set, its ids, and its shared tables on made-up
# files: one instance for the holders at a time, decoded again once every handle is gone, a prefetched table taken by
# Hold, a refusal kept.
wxl_add_unit_test(wxl-db2-catalog-core SOURCES CatalogTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)

# The wxl.db2 entry point (src/services/Db2Entry.cpp) on made-up files of real catalogue tables: Table() hands out each
# table's typed API (status, rows, parent from the relationship block or a field, arrays, strings, a sparse table,
# structSize truncation, refusals; FindBy and FindAllBy on a table of the test's own), Open() and Prefetch() read a table by its name.
wxl_add_unit_test(wxl-db2-table-api SOURCES TableApiTest.cpp TableApiTyped.cpp TableApiLookups.cpp TableApiOpen.cpp
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
# The GlobalColor table through its typed API: a made-up file; the same damaged three ways (refused, no crash, a warning); an empty one on the
# stock image (read as absent); and a data patch's reduced copy (dbfilesclient\globalcolor.db2 under the folder in $WXL_PATCH_DB; skipped without).
wxl_add_unit_test(wxl-db2-global-color SOURCES GlobalColorTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
add_test(NAME wxl-db2-global-color-patch COMMAND wxl-db2-global-color --patch)
set_tests_properties(wxl-db2-global-color-patch PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "WXL_PATCH_DB=$ENV{WXL_PATCH_DB}")
foreach(damage truncated magic layout)
    add_test(NAME wxl-db2-global-color-${damage} COMMAND wxl-db2-global-color --broken ${damage})
endforeach()
# An empty file falls through to the client's archives (io/ClientFile.cpp): the stock image's file layer, answered from memory.
wxl_add_stock_test(wxl-db2-global-color-empty SOURCES GlobalColorStockTest.cpp LINK wxl-db2-names)
target_include_directories(wxl-db2-global-color-empty PRIVATE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
wxl_add_unit_test(wxl-db2-locale SOURCES LocaleTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-names)
set_tests_properties(wxl-db2-locale PROPERTIES SKIP_RETURN_CODE 77
    ENVIRONMENT "WXL_DB2_LOCALE_EN=$ENV{WXL_DB2_LOCALE_EN};WXL_DB2_LOCALE_FR=$ENV{WXL_DB2_LOCALE_FR}")

# Every WDC5 table of some folders decoded with each field after the one before (the decoder before it read fields at
# their own bit offsets) and at its offset: the same rows and values field by field, or each difference with its layout
# (WXL_DB2_COMPARE_DIRS, folders separated by '|'; skipped without).
wxl_add_unit_test(wxl-db2-wdc5-offsets SOURCES Wdc5OffsetsCompare.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" LINK wxl-db2-decode)
set_tests_properties(wxl-db2-wdc5-offsets PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_COMPARE_DIRS=$ENV{WXL_DB2_COMPARE_DIRS}")

# The spell visual tables beside Wow.exe's own loads, on real files (WXL_DB2_VISUAL_DBC: the client's .dbc files,
# WXL_DB2_VISUAL_DIR: an export's dbfilesclient folder with the seven retail spell visual tables), the retail rows in
# place of the client's of their ids, and Wow.exe's own model attach lists on the joined tables; skipped without them.
wxl_add_stock_test(wxl-db2-spell-visual-stock SOURCES SpellVisualStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-spell-visual-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-spell-visual-stock PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_VISUAL_DBC=$ENV{WXL_DB2_VISUAL_DBC};WXL_DB2_VISUAL_DIR=$ENV{WXL_DB2_VISUAL_DIR}")

# The projectiles of the retail spell visuals (SpellVisualMissile) made into the client's SpellVisual rows, on real files
# (WXL_DB2_MISSILE_RETAIL: the eight retail spell visual tables, flat; WXL_DB2_MISSILE_DBC: the client's .dbc files;
# WXL_DB2_MISSILE_LISTFILE, optional: a listfile.csv for the models' paths): Fireball's retail visual 182402 gets its
# projectile, and on the visuals both clients hold the rows hold the client's own values; skipped without them.
wxl_add_unit_test(wxl-db2-spell-missile-retail SOURCES SpellMissileRetailTest.cpp
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-tables wxl-db2-decode)
set_tests_properties(wxl-db2-spell-missile-retail PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_MISSILE_RETAIL=$ENV{WXL_DB2_MISSILE_RETAIL};WXL_DB2_MISSILE_DBC=$ENV{WXL_DB2_MISSILE_DBC};WXL_DB2_MISSILE_LISTFILE=$ENV{WXL_DB2_MISSILE_LISTFILE}")

# The retail visuals the client would draw wrong (AnimKit animations, positioned and virtual attaches, moments),
# on real files (WXL_DB2_MISSILE_RETAIL: the 12.1.7 reference DBFilesClient folder); skipped without it.
wxl_add_unit_test(wxl-db2-spell-visual-fixes SOURCES SpellVisualFixesTest.cpp
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-tables wxl-db2-decode)
set_tests_properties(wxl-db2-spell-visual-fixes PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_MISSILE_RETAIL=$ENV{WXL_DB2_MISSILE_RETAIL}")

# The scale of a model attach carried by an effect name (folded, or a copy with a new id) on made-up tables; no game data.
wxl_add_unit_test(wxl-db2-spell-visual-scales SOURCES SpellVisualScalesTest.cpp
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-tables wxl-db2-decode)

# The emotes' prop kits on an export (RetailLoneKits, an attach's scale carried by its effect name), on its
# dbfilesclient folder (WXL_DB2_EXPORT_DIR); skipped without it.
wxl_add_unit_test(wxl-db2-emote-prop-kits SOURCES EmotePropKitsTest.cpp
    INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" LINK wxl-db2-tables wxl-db2-decode)
set_tests_properties(wxl-db2-emote-prop-kits PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_EXPORT_DIR=$ENV{WXL_DB2_EXPORT_DIR}")

# What the extension serves, as a digest to compare two builds (WXL_DB2_DIGEST_DBC: the client's .dbc files,
# WXL_DB2_DIGEST_DIR: an export's dbfilesclient folder; WXL_DB2_DIGEST_OUT: a file for the digest): the client tables
# its loads replace, loaded on the stock image, and every DB2 of the folder as the services decode it.
wxl_add_stock_test(wxl-db2-table-digest SOURCES TableDigest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-table-digest PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-table-digest PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_DIGEST_DBC=$ENV{WXL_DB2_DIGEST_DBC};WXL_DB2_DIGEST_DIR=$ENV{WXL_DB2_DIGEST_DIR};WXL_DB2_DIGEST_OUT=$ENV{WXL_DB2_DIGEST_OUT}")

# The retail wind's tables (WindSettings, Weather, AreaTable, BoneWindModifiers, BoneWindModifierModel) as the catalogue
# declares them, on real files (WXL_DB2_WIND_DIR: a folder holding them, flat or under DBFilesClient\; skipped without):
# each decodes under its layout and holds the rows the wind looks up.
wxl_add_unit_test(wxl-db2-wind-tables SOURCES WindTablesTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}"
    LINK wxl-db2-decode)
set_tests_properties(wxl-db2-wind-tables PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_WIND_DIR=$ENV{WXL_DB2_WIND_DIR}")

# The weapon enchantment visual rows the retail tables make: an M2's emitters from its header, and on an export's tables
# (WXL_ITEM_VISUAL_DIR: a dbfilesclient folder with itemvisuals.db2 and spellitemenchantment.db2; skipped without) the
# effect rows, the visuals' slots, the emitter limit and the enchantments' retail visuals.
wxl_add_unit_test(wxl-db2-item-visual SOURCES ItemVisualTest.cpp INCLUDE "${PROJECT_SOURCE_DIR}/src" LINK wxl-db2-tables)
set_tests_properties(wxl-db2-item-visual PROPERTIES SKIP_RETURN_CODE 77
    ENVIRONMENT "WXL_ITEM_VISUAL_DIR=$ENV{WXL_ITEM_VISUAL_DIR}")

# The weapon enchantment visual tables beside Wow.exe's own loads (WXL_ITEM_VISUAL_DBC: the client's .dbc files;
# WXL_ITEM_VISUAL_DIR: a dbfilesclient folder with itemvisuals.db2, spellitemenchantment.db2 and modelfilepath.db2;
# WXL_ITEM_VISUAL_MODELS: the models by path): the .dbc alone as Wow.exe loads it, then the retail rows winning;
# skipped without them.
wxl_add_stock_test(wxl-db2-item-visual-stock SOURCES ItemVisualStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-item-visual-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-item-visual-stock PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_ITEM_VISUAL_DBC=$ENV{WXL_ITEM_VISUAL_DBC};WXL_ITEM_VISUAL_DIR=$ENV{WXL_ITEM_VISUAL_DIR};WXL_ITEM_VISUAL_MODELS=$ENV{WXL_ITEM_VISUAL_MODELS}")

# ParticleColor beside Wow.exe's own load (WXL_PARTICLE_COLOR_DBC: a folder with the client's ParticleColor.dbc;
# WXL_PARTICLE_COLOR_DIR: a folder with particlecolor.db2): the .dbc alone, or the setting off, as Wow.exe loads it, then
# the retail rows winning over the client's of their ids and the ids only retail holds added; skipped without them.
wxl_add_stock_test(wxl-db2-particle-color-stock SOURCES ParticleColorStockTest.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-particle-color-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-particle-color-stock PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_PARTICLE_COLOR_DBC=$ENV{WXL_PARTICLE_COLOR_DBC};WXL_PARTICLE_COLOR_DIR=$ENV{WXL_PARTICLE_COLOR_DIR}")

# The client's Light, LightParams and LightSkybox beside Wow.exe's own code: its records and tables' globals as the stock code
# reads them, TransformLights where the join follows it, made-up retail files joined to tables laid by hand (the client's rows
# kept, the retail rows of the ids and maps it lacks added, a zone light's sphere emptied), and on real files
# (WXL_DB2_LIGHT_ROOT: a folder holding DBFilesClient\ with the retail tables, WXL_LIGHT_STOCK_DBC: a folder with the client's
# Light.dbc, LightParams.dbc and LightSkybox.dbc, WXL_LIGHT_OLD_DBC, optional: the same rows once converted) the rows an
# export gets; the real-file part is skipped without its folders.
wxl_add_stock_test(wxl-db2-light-stock SOURCES LightStockTest.cpp LightStockExport.cpp LINK wxl-db2-tables)
target_include_directories(wxl-db2-light-stock PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-light-stock PROPERTIES
    ENVIRONMENT "WXL_DB2_LIGHT_ROOT=$ENV{WXL_DB2_LIGHT_ROOT};WXL_LIGHT_STOCK_DBC=$ENV{WXL_LIGHT_STOCK_DBC};WXL_LIGHT_OLD_DBC=$ENV{WXL_LIGHT_OLD_DBC}")

# How long each table takes to load on the stock image with real files (WXL_DB2_TIMES_DBC: folders of the client's .dbc
# files, '|' between them, the first holding a file wins; WXL_DB2_TIMES_DIR: the deployment's dbfilesclient folder), and
# a digest of what each wrapped load serves, to compare two builds (WXL_DB2_TIMES_OUT); skipped without them.
file(GLOB WXL_DB2_TIMES_SRC CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/schemas/appearance/*.cpp"
                                              "${PROJECT_SOURCE_DIR}/src/schemas/light/LightTables.cpp"
                                              "${PROJECT_SOURCE_DIR}/src/schemas/light/LightBlend.cpp"
                                              "${PROJECT_SOURCE_DIR}/src/schemas/light/LightStore.cpp"
                                              "${PROJECT_SOURCE_DIR}/src/schemas/model/ModelStore.cpp"
                                              "${PROJECT_SOURCE_DIR}/src/schemas/sound/SoundKits.cpp")
wxl_add_stock_test(wxl-db2-load-times SOURCES LoadTimes.cpp ${WXL_DB2_TIMES_SRC} LINK wxl-db2-tables)
target_include_directories(wxl-db2-load-times PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_tests_properties(wxl-db2-load-times PROPERTIES LABELS corpus
    ENVIRONMENT "WXL_DB2_TIMES_DBC=$ENV{WXL_DB2_TIMES_DBC};WXL_DB2_TIMES_DIR=$ENV{WXL_DB2_TIMES_DIR};WXL_DB2_TIMES_OUT=$ENV{WXL_DB2_TIMES_OUT}")
