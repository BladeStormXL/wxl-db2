// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 header and section checks, and the reading of each section's ids, copies, relationships and offset map.

#include "Wdc5Sections.hpp"

#include "Fail.hpp"

#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace wxl_db2::wdc5::detail
{
    namespace
    {
        constexpr uint32_t kOffsetMapEntryBytes = 6; // uint32 offset, uint16 size
        constexpr uint32_t kCopyEntryBytes = 8;      // destination id, source id

        /// A sparse section (wowdev.wiki DB2, WDC5 section: variable records, then id list, copy table, offset map,
        /// relationship map and the offset map's id list) lies in the file: its records between its offset and
        /// offset_records_end, its blocks after them, one offset map entry and one id per record, no string block (its
        /// strings are inline). The 7 sparse tables of 12.1.7 end each section exactly where the next begins.
        bool CheckSparseSection(const SectionHeader& section, size_t size, std::string* error)
        {
            if (section.stringTableSize != 0) return Fail(error, "WDC5: a sparse section has a string block");
            if (section.offsetRecordsEnd < section.fileOffset || section.offsetRecordsEnd > size)
                return Fail(error, "WDC5: a sparse section's records end outside the file");
            if (section.offsetMapIdCount != section.recordCount)
                return Fail(error, "WDC5: a sparse section's offset map does not list one entry a record");
            const uint64_t blocks = uint64_t{section.idListSize} + uint64_t{section.copyTableCount} * kCopyEntryBytes +
                                    uint64_t{section.offsetMapIdCount} * (kOffsetMapEntryBytes + kIdBytes) +
                                    section.relationshipDataSize;
            if (blocks > size - section.offsetRecordsEnd) return Fail(error, "WDC5: truncated sparse section");
            return true;
        }

        bool ReadCopies(ByteCursor& cursor, uint32_t count, CopyList& copies, std::string* error)
        {
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t destination = 0, source = 0;
                if (!cursor.Read(destination) || !cursor.Read(source)) return Fail(error, "WDC5: truncated copy table");
                if (destination != source) copies.emplace_back(destination, source);
            }
            return true;
        }

        bool ReadRelationships(ByteCursor& cursor, uint32_t blockSize, SectionData& out, std::string* error)
        {
            const size_t start = cursor.Position();
            uint32_t count = 0, minId = 0, maxId = 0;
            if (!cursor.Read(count) || !cursor.Read(minId) || !cursor.Read(maxId))
                return Fail(error, "WDC5: truncated relationship header");
            for (uint32_t i = 0; i < count; ++i)
            {
                ReferenceEntry entry{};
                if (!cursor.Read(entry)) return Fail(error, "WDC5: truncated relationship data");
                out.parentByKey[entry.index] = entry.id;
            }
            const size_t consumed = cursor.Position() - start;
            if (consumed > blockSize || !cursor.Skip(blockSize - consumed))
                return Fail(error, "WDC5: malformed relationship-data size");
            return true;
        }
    }

    bool CheckHeader(const Header& header, size_t shapeCount, uint32_t expectedLayoutHash, std::string* error)
    {
        if (header.magic != kMagic) return Fail(error, "WDC5: invalid magic");
        if (expectedLayoutHash && header.layoutHash != expectedLayoutHash)
            return Fail(error, "WDC5: layout hash does not match the compiled schema");
        if (header.fieldCount == 0 || shapeCount != header.fieldCount)
            return Fail(error, "WDC5: physical field count does not match the compiled schema");
        if (header.sectionCount == 0 && header.recordCount != 0)
            return Fail(error, "WDC5: records exist but the section table is empty");
        return true;
    }

    /// Each section's records, strings and id list lie in the file, the sections together state no more of them
    /// than it holds (sections never share bytes) and as many records as the header: only then do those counts
    /// size the table. `strings` is the sections' string bytes. A header or a section stating more than the
    /// file's bytes back would otherwise reserve by that count (std::length_error, std::bad_alloc) before any
    /// block is read. The 1 165 WDC5 tables of 12.1.7 and the deployed ones all agree with their sections.
    bool CheckSections(const Header& header, const Metadata& meta, size_t size, uint64_t& strings, std::string* error)
    {
        uint64_t records = 0, recordBytes = 0, idBytes = 0;
        const bool sparse = (header.flags & kFlagSparse) != 0;
        for (const SectionHeader& section : meta.sections)
        {
            if (section.fileOffset > size) return Fail(error, "WDC5: section offset is outside the file");
            if (sparse)
            {
                // The offset map entries (6 bytes each, in the file) back the record count.
                if (!CheckSparseSection(section, size, error)) return false;
                recordBytes += section.offsetRecordsEnd - section.fileOffset;
                idBytes += section.idListSize;
                records += section.recordCount;
                continue;
            }
            const uint64_t room = size - section.fileOffset;
            const uint64_t bytes = uint64_t{section.recordCount} * header.recordSize;
            if (bytes > (std::numeric_limits<size_t>::max)()) return Fail(error, "WDC5: record byte count overflow");
            if (bytes > room) return Fail(error, "WDC5: truncated record block");
            if (section.stringTableSize > room - bytes) return Fail(error, "WDC5: truncated record/string block");
            if (section.idListSize > room - bytes - section.stringTableSize) return Fail(error, "WDC5: truncated id list");
            // A record of no bytes is backed by its id alone.
            if (header.recordSize == 0 && section.recordCount > section.idListSize / kIdBytes)
                return Fail(error, "WDC5: records of no bytes without an id each");
            recordBytes += bytes;
            idBytes += section.idListSize;
            records += section.recordCount;
            strings += section.stringTableSize;
        }
        if (recordBytes > size || strings > size || idBytes > size)
            return Fail(error, "WDC5: the sections state more records or strings than the file holds");
        if (records != header.recordCount)
            return Fail(error, "WDC5: the header states " + std::to_string(header.recordCount) + " records, its sections " +
                                   std::to_string(records));
        return true;
    }

    bool ReadSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                     CopyList& copies, std::string* error)
    {
        if (!cursor.Seek(section.fileOffset)) return Fail(error, "WDC5: section offset is outside the file");
        const size_t recordBytes = static_cast<size_t>(section.recordCount) * header.recordSize;
        if (header.recordSize && recordBytes / header.recordSize != section.recordCount)
            return Fail(error, "WDC5: record byte count overflow");
        if (cursor.Position() > cursor.Size() || recordBytes > cursor.Size() - cursor.Position())
            return Fail(error, "WDC5: truncated record block");
        out.records = cursor.Data() + cursor.Position();
        if (!cursor.Skip(recordBytes)) return Fail(error, "WDC5: truncated record/string block");
        out.strings = reinterpret_cast<const char*>(cursor.Data() + cursor.Position());
        if (!cursor.Skip(section.stringTableSize)) return Fail(error, "WDC5: truncated record/string block");

        if (section.idListSize % kIdBytes != 0 || !cursor.ReadArray(out.ids, section.idListSize / kIdBytes))
            return Fail(error, "WDC5: truncated id list");
        if (!out.ids.empty() && out.ids.size() != section.recordCount)
            return Fail(error, "WDC5: id-list length does not match section records");

        if (!ReadCopies(cursor, section.copyTableCount, copies, error)) return false;

        if (section.offsetMapIdCount != 0)
            return Fail(error, "WDC5: unexpected offset map in a non-sparse retail table");
        return !section.relationshipDataSize ||
               ReadRelationships(cursor, section.relationshipDataSize, out, error);
    }

    /// A sparse section's blocks after its records, in file order (wowdev.wiki DB2, WDC3 to WDC5 section): the id
    /// list, the copy table, the offset map, then the relationship map and the offset map's id list, those two the
    /// other way round under flag 0x02 (wowdev.wiki DB2, WDC4; 12.1.7's CollectableSource*Sparse). The ids are the id
    /// list's, else the offset map's; both, they must agree (they do in the 7 sparse tables of 12.1.7).
    bool ReadSparseSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                           std::vector<SparseEntry>& entries, CopyList& copies, std::string* error)
    {
        if (!cursor.Seek(section.offsetRecordsEnd)) return Fail(error, "WDC5: a sparse section's records end outside the file");
        if (section.idListSize % kIdBytes != 0 || !cursor.ReadArray(out.ids, section.idListSize / kIdBytes))
            return Fail(error, "WDC5: truncated id list");
        if (!out.ids.empty() && out.ids.size() != section.recordCount)
            return Fail(error, "WDC5: id-list length does not match section records");
        if (!ReadCopies(cursor, section.copyTableCount, copies, error)) return false;

        entries.resize(section.offsetMapIdCount);
        for (SparseEntry& entry : entries)
            if (!cursor.Read(entry.offset) || !cursor.Read(entry.size)) return Fail(error, "WDC5: truncated offset map");

        std::vector<uint32_t> mapIds;
        const bool idsFirst = (header.flags & kFlagSecondaryKey) != 0;
        if (idsFirst && !cursor.ReadArray(mapIds, section.offsetMapIdCount))
            return Fail(error, "WDC5: truncated offset map ids");
        if (section.relationshipDataSize && !ReadRelationships(cursor, section.relationshipDataSize, out, error))
            return false;
        if (!idsFirst && !cursor.ReadArray(mapIds, section.offsetMapIdCount))
            return Fail(error, "WDC5: truncated offset map ids");

        if (out.ids.empty()) out.ids = std::move(mapIds);
        else if (out.ids != mapIds) return Fail(error, "WDC5: a sparse section's id list and offset map ids differ");
        return true;
    }

    /// The bytes of each element of a sparse field: an integer's width from the field structure ((32 - bits) / 8,
    /// as TrinityCore's DB2FileLoaderSparseImpl::GetFieldSize); a string runs up to its NUL instead.
    bool SparseWidth(const FieldMeta& field, const ColumnMeta& column, size_t index, uint32_t& bytes, std::string* error)
    {
        if (static_cast<Compression>(column.compression) != Compression::None)
            return Fail(error, "WDC5: sparse field " + std::to_string(index) + " is compressed");
        const int32_t width = 32 - field.bits;
        if (width <= 0 || width > 32 || width % 8 != 0)
            return Fail(error, "WDC5: sparse field " + std::to_string(index) + " is " + std::to_string(width) + " bits wide");
        bytes = static_cast<uint32_t>(width) / 8;
        return true;
    }
}
