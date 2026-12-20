// SPDX-License-Identifier: GPL-3.0-or-later
// A declared DB2 table: a WDC5 file whose fields and relations are addressed by name.

#pragma once

#include "decode/Wdc5Table.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wxl_db2
{
    /// Lets a map keyed by std::string be searched with a std::string_view, without a copy.
    struct TransparentStringHash
    {
        using is_transparent = void;
        size_t operator()(std::string_view value) const noexcept { return std::hash<std::string_view>{}(value); }
    };

    /// A physical WDC field in file order. Arrays use elements > 1. `string`: its elements are strings, which a sparse
    /// table (offset map, strings inline) can only read declared (wdc5::FieldShape::string); other tables ignore it.
    struct Field
    {
        std::string_view name;
        uint16_t elements = 1;
        bool string = false;
    };

    /// Where a relationship takes its key from.
    enum class RelationSource : uint8_t
    {
        Field,
        RowId,
        ParentId, // the file's relationship block (DBD `noninline,relation`)
    };

    /// A link to another table, by name; neither table has to stay loaded.
    struct Relation
    {
        std::string_view name;
        RelationSource source = RelationSource::Field;
        std::string_view sourceField;
        uint16_t sourceElement = 0;
        std::string_view targetTable;
        std::string_view targetField = "@id";
    };

    /// The declaration of one table layout. Every physical field must be listed, in file order.
    struct Definition
    {
        std::string_view name;
        std::string_view filename; // under DBFilesClient\ unless it names a folder; read from DB2FilesClient\ first
        uint32_t layoutHash = 0;   // 0 accepts any layout
        std::span<const Field> fields;
        std::span<const Relation> relations{};
        bool required = true;
    };

    /// What one Table::Load took, for its line: the file read (the client's locale's first, then the plain one) and its
    /// decoding, in milliseconds.
    struct LoadTime
    {
        std::string path;        // the file read (DB2FilesClient\ or DBFilesClient\), else the file as the definition names it
        double readMs = 0;
        double decodeMs = 0;
        size_t fileBytes = 0;    // the file decoded (the last read)
        size_t rows = 0;
        bool loaded = false;
    };
    using LoadTimeFn = void (*)(const LoadTime& time);
    /// Where the time of each Table::Load goes (on the thread that loads it); none by default.
    void SetLoadTimeLog(LoadTimeFn log);

    constexpr size_t kMissingField = static_cast<size_t>(-1);

    /// One decoded table. Borrows the Definition only while loading.
    class Table
    {
    public:
        /// Reads the definition's file from the client and decodes it. `absent`, when given, tells a file that could not be
        /// read (true) from one that was read and refused (false) when the load fails.
        bool Load(const Definition& definition, std::string* error = nullptr, bool* absent = nullptr);
        /// Decodes a file already in memory.
        bool LoadBytes(const Definition& definition, const void* bytes, size_t size, std::string* error = nullptr);

        const wdc5::Row* Find(uint32_t id) const noexcept { return m_table.Find(id); }
        const std::vector<wdc5::Row>& Rows() const noexcept { return m_table.Rows(); }

        uint32_t Value(const wdc5::Row& row, size_t field, size_t element = 0) const noexcept;
        uint32_t Value(const wdc5::Row& row, std::string_view field, size_t element = 0) const noexcept;
        /// The field's position, kMissingField when it was not declared.
        size_t FieldIndex(std::string_view field) const noexcept;
        size_t ElementCount(std::string_view field) const noexcept;
        /// A string field's text: "" when it holds none, null when the field cannot hold strings.
        const char* String(const wdc5::Row& row, std::string_view field, size_t element = 0) const noexcept;
        /// The same by the field's position (as Value's).
        const char* String(const wdc5::Row& row, size_t field, size_t element = 0) const noexcept
        {
            return m_table.String(row, field, element);
        }
        uint32_t RelationKey(const wdc5::Row& row, std::string_view relation) const noexcept;

        uint32_t LayoutHash() const noexcept { return m_table.LayoutHash(); }
        uint32_t TableHash() const noexcept { return m_table.TableHash(); }
        /// Where the decoded table's bytes sit (wdc5::Table::Measure: rows, packed values, strings, id index, layout).
        wdc5::Footprint Measure() const noexcept { return m_table.Measure(); }

    private:
        struct RelationBinding
        {
            RelationSource source = RelationSource::Field;
            size_t field = kMissingField;
            uint16_t element = 0;
        };

        bool Bind(const Definition& definition, std::vector<wdc5::FieldShape>& shapes, std::string* error);
        bool ReadAndDecode(const Definition& definition, std::string* error, LoadTime& time, bool* absent);

        wdc5::Table m_table;
        std::unordered_map<std::string, size_t, TransparentStringHash, std::equal_to<>> m_fields;
        std::unordered_map<std::string, RelationBinding, TransparentStringHash, std::equal_to<>> m_relations;
    };

    /// Checks a set of definitions together (names, fields, relation targets) before any is decoded.
    bool ValidateDefinitions(std::span<const Definition> definitions, std::string* error = nullptr);

    /// The bytes Table::Load decodes for a table file, read on the calling thread (the client's files: the main thread only): the client's
    /// locale's file when the data holds one of that locale (`localized`), else the plain file (`why` says why not the locale's). `path`
    /// is the plain file's path, the one Table::Load notes; `from`, when given, the file read (each is looked for under
    /// DB2FilesClient\ first, then under DBFilesClient\). False when neither could be read.
    bool ReadTableBytes(std::string_view filename, std::vector<uint8_t>& bytes, std::string& path, bool& localized, std::string& why,
                        std::string* from = nullptr);
}
