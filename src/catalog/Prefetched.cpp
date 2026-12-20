// SPDX-License-Identifier: GPL-3.0-or-later
// A table file read on the calling thread and decoded on a worker.

#include "catalog/Prefetched.hpp"

#include "table/TableLocale.hpp"

#include <wxl/Log.hpp>

namespace wxl_db2::catalog
{
    std::unique_ptr<Prefetched> Prefetched::Start(const Definition& definition)
    {
        std::unique_ptr<Prefetched> pending(new Prefetched);
        pending->m_definition = definition;
        if (!ReadTableBytes(definition.filename, pending->m_bytes, pending->m_path, pending->m_localized, pending->m_why,
                            &pending->m_from))
            return nullptr;
        pending->m_started = Stopwatch();
        Prefetched* const self = pending.get();
        self->m_table = std::async(std::launch::async, [self]() -> std::unique_ptr<Table> {
            const Stopwatch decoding;
            std::unique_ptr<Table> table;
            try
            {
                table = std::make_unique<Table>();
                std::string error;
                if (!table->LoadBytes(self->m_definition, self->m_bytes.data(), self->m_bytes.size(), &error)) table.reset();
            }
            catch (...)
            {
                table.reset();
            }
            std::vector<uint8_t>().swap(self->m_bytes); // the decoded table holds its own copy of what it keeps
            self->m_decodeMs = decoding.Ms();
            return table;
        });
        return pending;
    }

    std::unique_ptr<Table> Prefetched::Take()
    {
        const double asked = m_started.Ms();
        std::unique_ptr<Table> table;
        try
        {
            table = m_table.get();
        }
        catch (...)
        {
        }
        const double waited = m_started.Ms() - asked;
        if (!table)
        {
            wxl::Log::Warn("db2: {} was not decoded on its own thread: read again now", m_path);
            return nullptr;
        }
        if (m_localized) locale::Note(m_path, true, {});
        else if (!locale::Current().empty()) locale::Note(m_path, false, m_why);
        // What the table holds in memory for the rest of the session (a 32-bit client's address space is counted): its own vectors.
        const wdc5::Footprint bytes = table->Measure();
        wxl::Log::Info("db2: {} decoded on a thread of its own in {:.0f} ms ({} rows); asked for {:.0f} ms after its file was read, "
                       "{:.1f} ms waited; {:.1f} MiB held (rows {:.1f}, values {:.1f}, strings {:.1f}, id index {:.1f}, layout {:.2f})",
                       m_from, m_decodeMs, table->Rows().size(), asked, waited, bytes.Total() / 1048576.0,
                       bytes.rowBytes / 1048576.0, bytes.valueBytes / 1048576.0, bytes.stringBytes / 1048576.0,
                       bytes.indexBytes / 1048576.0, bytes.metaBytes / 1048576.0);
        return table;
    }
}
