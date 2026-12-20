# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-db2 VERSION 1.2.0 LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)

# The table decoders and declared tables: no client code, so the tests link them directly.
file(GLOB WXL_DB2_DECODE_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/decode/*.cpp")
list(APPEND WXL_DB2_DECODE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/table/Db2Table.cpp")
add_library(wxl-db2-decode STATIC ${WXL_DB2_DECODE_SRC})
target_include_directories(wxl-db2-decode PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>"
                                                 "$<INSTALL_INTERFACE:include/wxl-db2>")
set_target_properties(wxl-db2-decode PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The client's tables loaded natively: the bindings, the decoder into the client's records and the wrapped loads
# (the extension installs them; the package lets a stock-image harness call them).
file(GLOB WXL_DB2_TABLES_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/tables/*.cpp"
                                               "${CMAKE_CURRENT_SOURCE_DIR}/src/native/*.cpp"
                                               "${CMAKE_CURRENT_SOURCE_DIR}/src/schemas/spellvisual/*.cpp"
                                               "${CMAKE_CURRENT_SOURCE_DIR}/src/schemas/itemvisual/*.cpp")
list(FILTER WXL_DB2_TABLES_SRC EXCLUDE REGEX "/Install.cpp$")
add_library(wxl-db2-tables STATIC ${WXL_DB2_TABLES_SRC})
target_link_libraries(wxl-db2-tables PUBLIC wxl-db2-decode wxl-db2-names WarcraftXL::game)
set_target_properties(wxl-db2-tables PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Names by FileDataID for the process: the content packs' listfile indexes, published as wxl.fdid (the package lets
# a stock-image harness hand the same table to its code), and the catalogue's shared tables, which every store holds,
# with the wxl.db2 function table over them (published by src/services/Db2Service.cpp).
file(GLOB WXL_DB2_NAMES_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/names/*.cpp")
list(APPEND WXL_DB2_NAMES_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/schemas/fdid/FdidResolver.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/Catalog.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/Prefetched.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/services/Db2Entry.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/services/TableApis.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/table/Db2TableFile.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/table/TableLocale.cpp"
                              "${CMAKE_CURRENT_SOURCE_DIR}/src/io/ClientFile.cpp")
add_library(wxl-db2-names STATIC ${WXL_DB2_NAMES_SRC})
target_link_libraries(wxl-db2-names PUBLIC wxl-db2-decode WarcraftXL::game)
set_target_properties(wxl-db2-names PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

file(GLOB_RECURSE WXL_DB2_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM WXL_DB2_SRC ${WXL_DB2_DECODE_SRC} ${WXL_DB2_TABLES_SRC} ${WXL_DB2_NAMES_SRC})
wxl_add_extension(wxl-db2
    SOURCES ${WXL_DB2_SRC}
    MANIFEST wxl.json
    SETTINGS src/Db2Settings.hpp
    LINK WarcraftXL::game wxl-db2-tables wxl-db2-names)
target_include_directories(wxl-db2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# find_package(wxl-db2-tables): the libraries and the headers a harness names.
include(CMakePackageConfigHelpers)
set_target_properties(wxl-db2-decode PROPERTIES EXPORT_NAME decode)
set_target_properties(wxl-db2-tables PROPERTIES EXPORT_NAME tables)
set_target_properties(wxl-db2-names PROPERTIES EXPORT_NAME names)
install(TARGETS wxl-db2-decode wxl-db2-tables wxl-db2-names EXPORT wxl-db2-tables ARCHIVE DESTINATION lib)
install(FILES src/names/FdidTable.hpp DESTINATION include/wxl-db2/names)
install(FILES src/tables/Binding.hpp src/tables/NativeTable.hpp src/tables/LiquidTables.hpp src/tables/GroundEffectTables.hpp
              src/tables/StockFiles.hpp
        DESTINATION include/wxl-db2/tables)
install(EXPORT wxl-db2-tables NAMESPACE wxl-db2:: DESTINATION lib/cmake/wxl-db2-tables FILE wxl-db2-tablesTargets.cmake)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/wxl-db2-tablesConfig.cmake"
     "include(CMakeFindDependencyMacro)\nfind_dependency(WarcraftXL 1.2 CONFIG)\n"
     "include(\"\${CMAKE_CURRENT_LIST_DIR}/wxl-db2-tablesTargets.cmake\")\n")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/wxl-db2-tablesConfigVersion.cmake"
                                 COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/wxl-db2-tablesConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/wxl-db2-tablesConfigVersion.cmake"
        DESTINATION lib/cmake/wxl-db2-tables)

enable_testing()
wxl_add_load_test(wxl-db2)

wxl_add_unit_test(wxl-db2-decode-test SOURCES tests/DecodeTest.cpp LINK wxl-db2-decode)
wxl_add_unit_test(wxl-db2-string-test SOURCES tests/StringTest.cpp LINK wxl-db2-decode)
# The record bit reader against a bit-by-bit reading: every start bit and width, never a byte past the record.
wxl_add_unit_test(wxl-db2-bit-reader SOURCES tests/BitReaderTest.cpp INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-decode)
# A truncated or damaged WDC5 file under the services' decoder: refused with a reason, nothing sized by a count the file
# does not back, no exception out of the load (every shorter file, every header field set to values no file holds).
wxl_add_unit_test(wxl-db2-harden-decode SOURCES tests/HardenDecodeTest.cpp INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-decode)
# The flat storage: dense and sorted indexes, extreme ids, copies, strings, narrow columns, against the old layout.
wxl_add_unit_test(wxl-db2-flat-test SOURCES tests/FlatStorageTest.cpp INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-decode)
# Sparse tables (records through an offset map, strings inline) built in memory: rows, inline strings, padding, copies,
# sections under a key left out, inline ids, relationship maps in both orders; damaged files refused.
wxl_add_unit_test(wxl-db2-sparse-test SOURCES tests/SparseTest.cpp INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-decode)
# A real sparse table decoded and written out row by row for an independent reader, with its decode time and memory:
# wxl-db2-sparse-corpus <file.db2> <string fields> [<rows.tsv>] [<loads>] (skipped without arguments).
wxl_add_unit_test(wxl-db2-sparse-corpus SOURCES tests/SparseCorpus.cpp LINK wxl-db2-decode)
set_tests_properties(wxl-db2-sparse-corpus PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus)
# Real tables, old layout against flat: parity row for row and the bytes each holds (skipped without the files).
wxl_add_unit_test(wxl-db2-footprint SOURCES tests/Db2Footprint.cpp INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-decode)
set_tests_properties(wxl-db2-footprint PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus)
# The lighting tables as 12.1.7 holds them (a folder with DBFilesClient\ of the full files, or of a map's export), evaluated
# for map 2706 against an independent reader's values; skipped without WXL_DB2_LIGHT_ROOT.
wxl_add_unit_test(wxl-db2-light-test SOURCES tests/LightTest.cpp
    src/schemas/light/LightTables.cpp src/schemas/light/LightBlend.cpp src/schemas/light/LightStore.cpp
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-names)
set_tests_properties(wxl-db2-light-test PROPERTIES SKIP_RETURN_CODE 77 LABELS corpus
    ENVIRONMENT "WXL_DB2_LIGHT_ROOT=$ENV{WXL_DB2_LIGHT_ROOT};WXL_DB2_LIGHT_EXPECT=$ENV{WXL_DB2_LIGHT_EXPECT}")
# The map locks of wxl.light on made-up lighting tables: set, refused, cleared, the camera's state on a locked map that
# Light's clear set everywhere, other maps and Evaluate unchanged, and the service's table as a version 1 reader sees it.
wxl_add_unit_test(wxl-db2-light-lock SOURCES tests/LightLockTest.cpp
    src/schemas/light/LightTables.cpp src/schemas/light/LightBlend.cpp src/schemas/light/LightStore.cpp
    src/services/LightService.cpp
    INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/tests" LINK wxl-db2-names)
add_subdirectory(tests)
