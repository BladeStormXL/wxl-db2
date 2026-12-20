<div align="center">

<img src="assets/banner.svg" alt="wxl-db2" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
![Client](https://img.shields.io/badge/client-3.3.5a%20·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)
[![SDK](https://img.shields.io/badge/SDK-1.2-d49a45?style=flat-square&labelColor=0a0a0a)](https://github.com/WarcraftXL/wxl-sdk)

</div>

# wxl-db2

A WarcraftXL client extension that reads the data tables (`.db2` files) of newer clients and serves them to the client and to other extensions.

Each `.db2` file is looked for under `DB2FilesClient\` first, then under `DBFilesClient\`, so the data can keep its `.db2` files apart from the client's `.dbc` files (which stay in `DBFilesClient\`, where Wow.exe looks for them). The rule holds for every `.db2` the extension opens: the tables (`DB2FilesClient\<name>.db2`), the locale's files (`DB2FilesClient\<locale>\<name>.db2`, setting `LocalizedTables`) and a map's FileDataID tables (`World\Maps\<map>\DB2FilesClient\`). A loose file or the `Data\Patch-Z.MPQ\` folder still stands over the archives; within each, `DB2FilesClient\` comes first. The client log names the file each table was read from.

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk prefix>
cmake --build build --config Release
ctest --test-dir build -C Release
```

From Linux, with llvm-mingw and wine:

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<sdk prefix> \
      -DCMAKE_TOOLCHAIN_FILE=<sdk prefix>/lib/cmake/WarcraftXL/toolchain/mingw-i686.cmake
cmake --build build && ctest --test-dir build
```

Documentation: wxl_docs/extensions/wxl-db2
