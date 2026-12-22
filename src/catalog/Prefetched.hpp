// SPDX-License-Identifier: GPL-3.0-or-later
// A table file read on the calling thread and decoded on a worker: the catalogue's prefetch.

#pragma once

#include "decode/Stopwatch.hpp"
#include "table/Db2Table.hpp"

#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace wxl_db2::catalog
{
    /// A table whose file was read (ReadTableBytes) and whose decoding runs on a worker. Not movable: the worker
    /// reads its members. The destructor waits for the worker.
    class Prefetched
    {
    public:
        /// Reads `definition`'s file on the calling thread (the client's files: the main thread only) and starts the
        /// decoding. The definition's views must stay valid until this object is gone. Null when the file cannot be read.
        static std::unique_ptr<Prefetched> Start(const Definition& definition);

        /// Waits for the decoding, notes which file was read (the client's locale's or the plain one) and logs the
        /// table's footprint. Null when the decoding failed (logged): the caller reads the table again itself.
        std::unique_ptr<Table> Take();

        Prefetched(const Prefetched&) = delete;
        Prefetched& operator=(const Prefetched&) = delete;
        ~Prefetched() = default;

    private:
        Prefetched() = default;

        // Declared before the members the worker reads: destroyed after the future, which waits for the worker.
        Definition m_definition;
        std::vector<uint8_t> m_bytes;
        std::string m_path, m_why, m_from;   // m_from: the file read (DB2FilesClient\ or DBFilesClient\)
        bool m_localized = false;
        Stopwatch m_started;
        double m_decodeMs = 0;
        std::future<std::unique_ptr<Table>> m_table;
    };
}
