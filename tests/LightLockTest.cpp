// SPDX-License-Identifier: GPL-3.0-or-later
// A map lit by one Light everywhere (wxl.light's map locks), on made-up lighting tables (Light, LightData, LightParams,
// LightSkybox, a zone light) written as loose DBFilesClient\ files under a temporary folder (the working directory the
// loose files are read from): the lock set, refused and cleared, the camera's state on a locked map (CurrentAt, what Current
// refreshes each frame) that Light's clear set wherever the place, no zone light blended, the other maps and Evaluate
// unchanged; and the service's table as a version 1 reader sees it.

#include "Check.hpp"
#include "Wdc5Writer.hpp"
#include "catalog/gen/Light.gen.hpp"
#include "catalog/gen/LightData.gen.hpp"
#include "catalog/gen/LightParams.gen.hpp"
#include "catalog/gen/LightSkybox.gen.hpp"
#include "catalog/gen/ZoneLight.gen.hpp"
#include "catalog/gen/ZoneLightPoint.gen.hpp"
#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"

#include <wxl/Light.hpp>

#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using test::Check;
    namespace fs = std::filesystem;
    namespace light = wxl_db2::light;
    namespace catalog = wxl_db2::catalog;

    constexpr int kMapA = 5000;   // a global Light 1 (set 101) and a positioned Light 2 (set 102)
    constexpr int kMapB = 6000;   // a global Light 3 (set 103) and a positioned Light 4 (set 104)

    uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

    /// One row of a made-up file: its id and the values of the fields it names (field name -> elements); the others 0.
    struct RowSpec
    {
        uint32_t id = 0;
        std::map<std::string, std::vector<uint32_t>> values;
        uint32_t parent = 0; // the relationship block's parent (ZoneLightPoint's ZoneLight)
    };

    void WriteTable(const fs::path& folder, const catalog::Entry& entry, const std::vector<RowSpec>& rows)
    {
        std::vector<uint16_t> shapes;
        for (const wxl_db2::Field& field : entry.definition->fields) shapes.push_back(std::max<uint16_t>(1, field.elements));
        const std::vector<uint8_t> widths(shapes.size(), 32);
        test::wdc5w::Section section;
        for (const RowSpec& spec : rows)
        {
            test::wdc5w::Row row;
            row.id = spec.id;
            row.parent = spec.parent;
            for (size_t f = 0; f < shapes.size(); ++f)
            {
                const std::string name(entry.definition->fields[f].name);
                const auto given = spec.values.find(name);
                for (size_t e = 0; e < shapes[f]; ++e)
                {
                    uint32_t v = 0;
                    if (name == "ID") v = spec.id;
                    if (given != spec.values.end() && e < given->second.size()) v = given->second[e];
                    if (name == "Name") row.texts[row.values.size()] = "sky";
                    row.values.push_back(v);
                }
            }
            section.rows.push_back(row);
        }
        const std::vector<uint8_t> bytes = test::wdc5w::Write(entry.definition->layoutHash, shapes, widths, { section });
        std::ofstream out(folder / "DBFilesClient" / entry.definition->filename, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    }

    RowSpec LightRow(uint32_t id, int map, float x, float y, float z, float start, float end, uint32_t params)
    {
        return { id, { { "GameCoords", { Bits(x), Bits(y), Bits(z) } },
                       { "GameFalloffStart", { Bits(start) } },
                       { "GameFalloffEnd", { Bits(end) } },
                       { "ContinentID", { static_cast<uint32_t>(map) } },
                       { "LightParamsID", { params, 0, 0, 0, 0, 0, 0, 0 } } } };
    }

    /// One day stamp of a set at time 0: its direct colour tells the sets apart.
    RowSpec DataRow(uint32_t id, uint32_t params, uint32_t direct, float fogEnd)
    {
        return { id, { { "LightParamID", { params } }, { "Time", { 0x10000u } }, { "DirectColor", { direct } },
                       { "FogEnd", { Bits(fogEnd) } } } };
    }

    RowSpec ParamsRow(uint32_t id, float glow) { return { id, { { "Glow", { Bits(glow) } } } }; }

    void WriteTables(const fs::path& folder)
    {
        WriteTable(folder, catalog::kLight,
                   { LightRow(1, kMapA, 0, 0, 0, 0, 0, 101), LightRow(2, kMapA, 100, 100, 0, 10, 20, 102),
                     LightRow(3, kMapB, 0, 0, 0, 0, 0, 103), LightRow(4, kMapB, -100, -100, 0, 10, 20, 104),
                     LightRow(5, kMapA, 300, 300, 0, 10, 20, 0), LightRow(6, kMapA, -500, -500, 0, 10, 20, 104) });
        WriteTable(folder, catalog::kLightData,
                   { DataRow(1001, 101, 0x640000, 1000.0f), DataRow(1002, 102, 0x006400, 2000.0f),
                     DataRow(1003, 103, 0x000064, 3000.0f), DataRow(1004, 104, 0x323232, 4000.0f) });
        WriteTable(folder, catalog::kLightParams,
                   { ParamsRow(101, 0.1f), ParamsRow(102, 0.2f), ParamsRow(103, 0.3f), ParamsRow(104, 0.4f) });
        // The store resolves LightSkybox's columns as it loads: the client's data always holds the table.
        WriteTable(folder, catalog::kLightSkybox, { RowSpec{ 1, { { "SkyboxFileDataID", { 1234 } } } } });
        // A zone light of map A: Light 6 over the square of 200 yards around (-500, -500).
        WriteTable(folder, catalog::kZoneLight,
                   { RowSpec{ 50, { { "MapID", { kMapA } }, { "LightID", { 6 } }, { "Zmin", { Bits(-1000.0f) } }, { "Zmax", { Bits(1000.0f) } } } } });
        const float corners[4][2] = { { -600, -600 }, { -400, -600 }, { -400, -400 }, { -600, -400 } };
        std::vector<RowSpec> points;
        for (uint32_t i = 0; i < 4; ++i)
            points.push_back(RowSpec{ 60 + i, { { "Pos", { Bits(corners[i][0]), Bits(corners[i][1]) } }, { "PointOrder", { i } } }, 50 });
        WriteTable(folder, catalog::kZoneLightPoint, points);
    }

    bool Near(float a, float b) { return std::fabs(a - b) <= 1e-3f; }

    const float kFar[3] = { 5000.0f, 5000.0f, 0.0f };      // outside every positioned Light: the global one
    const float kAtLight2[3] = { 100.0f, 100.0f, 0.0f };   // inside Light 2's inner radius
    const float kAtLight4[3] = { -100.0f, -100.0f, 0.0f }; // inside Light 4's inner radius
    const float kInZone[3] = { -500.0f, -500.0f, 0.0f };   // deep inside zone light 50 (Light 6, set 104)

    void Unlocked()
    {
        const light::LightState away = light::CurrentAt(kMapA, kFar, 0.0f);
        Check(light::Status().loaded && away.valid && away.lightId == 1 && away.paramsId == 101 && Near(away.direct.r, 100 / 255.0f),
              "unlocked: away from Light 2 the camera is lit by the map's global Light 1 (set 101)");
        const light::LightState inside = light::CurrentAt(kMapA, kAtLight2, 0.0f);
        Check(inside.valid && inside.lightId == 2 && inside.paramsId == 102, "unlocked: inside Light 2 the camera is lit by it (set 102)");
        const light::LightState zone = light::CurrentAt(kMapA, kInZone, 0.0f);
        Check(zone.valid && zone.lightId == 6 && zone.paramsId == 104, "unlocked: inside zone light 50 the camera is lit by its Light 6 (set 104)");
        Check(light::MapLock(kMapA) == 0 && light::MapLock(kMapB) == 0, "no map is locked before SetMapLock");
    }

    void Locked()
    {
        Check(light::SetMapLock(kMapA, 2) && light::MapLock(kMapA) == 2, "SetMapLock(map A, Light 2): set");
        const light::LightState away = light::CurrentAt(kMapA, kFar, 0.0f);
        const light::LightState inside = light::CurrentAt(kMapA, kAtLight2, 0.0f);
        Check(away.valid && away.lightId == 2 && away.paramsId == 102 && Near(away.direct.g, 100 / 255.0f) && Near(away.fogEnd, 2000.0f) &&
                  Near(away.glow, 0.2f),
              "locked: away from Light 2 the camera gets Light 2's clear set at full weight (colours, fog, LightParams)");
        Check(inside.valid && inside.lightId == 2 && inside.paramsId == 102 && Near(inside.direct.g, away.direct.g) && Near(inside.fogEnd, away.fogEnd),
              "locked: inside Light 2, the same state as anywhere else on the map");
        const light::LightState zone = light::CurrentAt(kMapA, kInZone, 0.0f);
        Check(zone.valid && zone.lightId == 2 && zone.paramsId == 102 && Near(zone.direct.r, 0.0f) && Near(zone.direct.g, away.direct.g),
              "locked: inside the zone light, Light 2's set alone (no zone light blended)");
        const light::LightState wrapped = light::CurrentAt(kMapA, kFar, 2880.0f + 10.0f);
        Check(wrapped.valid && wrapped.paramsId == 102, "locked: the time wraps into the day as Evaluate's");

        const light::LightState place = light::Evaluate(kMapA, kFar, 0.0f);
        Check(place.valid && place.lightId == 1 && place.paramsId == 101, "locked: Evaluate at a place stays the tables' answer");

        const light::LightState other = light::CurrentAt(kMapB, kFar, 0.0f);
        const light::LightState otherNear = light::CurrentAt(kMapB, kAtLight4, 0.0f);
        Check(other.valid && other.lightId == 3 && other.paramsId == 103 && otherNear.valid && otherNear.lightId == 4,
              "another map: unchanged, its own global Light far from Light 4, and its Light 4 inside it");
        Check(light::MapLock(kMapB) == 0, "another map: not locked");
    }

    void Refused()
    {
        Check(!light::SetMapLock(kMapB, 2) && light::MapLock(kMapB) == 0, "a Light of another map is refused: the map stays unlocked");
        Check(!light::SetMapLock(kMapA, 5), "a Light without a set is refused");
        Check(light::MapLock(kMapA) == 0 && light::CurrentAt(kMapA, kFar, 0.0f).lightId == 1,
              "a refused lock leaves the map unlocked (its earlier lock cleared)");
        Check(!light::SetMapLock(kMapA, 999), "an unknown Light is refused");
        Check(!light::SetMapLock(7000, 1), "a map the tables do not light is refused");
    }

    void Cleared()
    {
        Check(light::SetMapLock(kMapA, 2) && light::SetMapLock(kMapB, 4), "two maps locked at once");
        Check(light::CurrentAt(kMapA, kFar, 0.0f).lightId == 2 && light::CurrentAt(kMapB, kFar, 0.0f).lightId == 4,
              "each map lit by its own locked Light");
        Check(light::SetMapLock(kMapA, 0) && light::MapLock(kMapA) == 0, "SetMapLock(map, 0): cleared");
        Check(light::CurrentAt(kMapA, kFar, 0.0f).lightId == 1 && light::CurrentAt(kMapA, kAtLight2, 0.0f).lightId == 2,
              "cleared: the map follows its Lights around the camera again");
        Check(light::MapLock(kMapB) == 4 && light::CurrentAt(kMapB, kFar, 0.0f).lightId == 4, "clearing one map keeps the other's lock");
        Check(light::SetMapLock(kMapB, 0) && light::SetMapLock(kMapB, 0), "clearing an unlocked map is no error");
    }

    // The layout a reader built against version 1 of the header knows: its members where they were, the new ones after.
    static_assert(offsetof(WXL_LightApi, Current) == 28 && offsetof(WXL_LightApi, SkyboxRows) == 72,
                  "version 1's members keep their offsets");
    static_assert(offsetof(WXL_LightApi, SetMapLock) == 76 && offsetof(WXL_LightApi, MapLock) == 80 && sizeof(WXL_LightApi) == 84,
                  "version 2's members are appended");
    static_assert(wxl::ServiceTraits<wxl::Light>::kVersion == 1, "a reader of this header asks for version 1 or more");

    void Service()
    {
        const WXL_LightApi& api = wxl_db2::LightEntry();
        Check(api.structSize == sizeof(WXL_LightApi) && api.apiVersion == WXL_LIGHT_API_VERSION && WXL_LIGHT_API_VERSION == 2,
              "the table names its size and version 2");
        const wxl::Light reader(&api);
        Check(reader.CanLockMaps() && reader.CanEvaluateParams() && reader.CanZoneLights() && reader.CanReadRows(),
              "a version 2 reader sees every member");
        Check(api.SetMapLock(kMapA, 2) == 1 && api.MapLock(kMapA) == 2 && light::CurrentAt(kMapA, kFar, 0.0f).lightId == 2,
              "SetMapLock and MapLock through the table");
        Check(api.SetMapLock(kMapA, 999) == 0 && api.MapLock(kMapA) == 0, "a refused lock through the table answers 0");
        Check(api.SetMapLock(kMapA, 0) == 1, "a cleared lock through the table answers 1");

        // A version 1 table (as an older wxl-db2 publishes it): the new members are not offered to a reader.
        WXL_LightApi older{};
        std::memcpy(&older, &api, offsetof(WXL_LightApi, SetMapLock));
        older.structSize = static_cast<uint32_t>(offsetof(WXL_LightApi, SetMapLock));
        older.apiVersion = 1;
        const wxl::Light olderReader(&older);
        Check(!olderReader.CanLockMaps() && olderReader.CanReadRows() && olderReader.CanEvaluateParams(),
              "a version 1 table: no map locks, the version 1 members still there");

        // A reader built for version 1 reads the version 2 table through its own members.
        WXL_LightState state{};
        Check(api.Current && api.EvaluateParams && api.EvaluateParams(102, 0.0f, &state) == 1 && state.paramsId == 102,
              "a version 1 member (EvaluateParams) answers on the version 2 table");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-lightlock-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    WriteTables(folder);
    const fs::path before = fs::current_path();
    fs::current_path(folder);

    Unlocked();
    Locked();
    Refused();
    Cleared();
    Service();

    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
