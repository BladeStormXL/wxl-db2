// SPDX-License-Identifier: GPL-3.0-or-later
// The lighting tables of a 12.1.7 client decoded and evaluated: Light, LightData, LightParams and LightSkybox as the
// real files hold them (the full retail files or a map's reduced export), against values read by an independent
// reader. WXL_DB2_LIGHT_ROOT: a folder holding DBFilesClient\ with the four .db2 files; WXL_DB2_LIGHT_EXPECT:
// "full" (all of retail) or "export" (the map 2706 export). Skipped without the folder.

#include "Check.hpp"
#include "schemas/light/LightStore.hpp"
#include "schemas/light/LightTables.hpp"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#define CHDIR _chdir
#else
#include <unistd.h>
#define CHDIR chdir
#endif

namespace
{
    using namespace test;
    namespace light = wxl_db2::light;

    bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
    bool Rgb(const light::Rgb& c, uint32_t packed)
    {
        return Near(c.r, ((packed >> 16) & 0xFF) / 255.0f) && Near(c.g, ((packed >> 8) & 0xFF) / 255.0f) &&
               Near(c.b, (packed & 0xFF) / 255.0f);
    }
}

int main()
{
    const char* root = std::getenv("WXL_DB2_LIGHT_ROOT");
    const char* expect = std::getenv("WXL_DB2_LIGHT_EXPECT");
    if (!root || !*root || CHDIR(root) != 0)
    {
        std::printf("skipped: needs WXL_DB2_LIGHT_ROOT\n");
        return 77;
    }
    const bool full = expect && std::string(expect) == "full";

    // Map 2706 (Undermine): its global light, then a point light's centre, at the first stamp of each day curve (time 0).
    const float far[3] = {0.0f, 0.0f, 0.0f};
    const light::LightState global = light::Evaluate(2706, far, 0.0f);
    const light::StoreStatus& status = light::Status();
    std::printf("     %u lights, %u data rows, %u param sets, %u skyboxes%s%s\n", status.lights, status.data, status.params,
                status.skyboxes, status.error.empty() ? "" : "; ", status.error.c_str());
    Check(status.loaded && !status.failed, "Light, LightData, LightParams and LightSkybox decode");
    // The export holds map 2706's lights, those of the other exported maps (2773, 2127 since) and the lights its liquids name.
    Check(full ? status.lights == 5364 + 12 : status.lights >= 14, "the Light rows (copies included) are all read");
    Check(status.params > 1000, "LightParams read whole");
    Check(global.valid && global.lightId == 13346 && global.paramsId == 6412, "map 2706: its global light, set 6412");
    Check(Rgb(global.direct, 0x81a5ca) && Rgb(global.ambient, 0x3b506a), "set 6412 at time 0: direct and ambient colours");
    Check(Rgb(global.skyTop, 0x1c4c72) && Rgb(global.horizonAmbient, 0x374962), "set 6412 at time 0: sky top and horizon ambient");
    Check(Near(global.fogDensity, 5.0f) && Near(global.glow, 0.25f) && global.paramsFlags == 256,
          "set 6412: fog density, glow and flags (LightParams)");

    const float inside[3] = {-338.677f, 68.552f, -185.308f};   // Light 13506's game coordinates
    const light::LightState point = light::Evaluate(2706, inside, 0.0f);
    Check(point.valid && point.lightId == 13506 && point.paramsId == 6463, "at light 13506's centre: its own set 6463");
    Check(Rgb(point.direct, 0x546083) && Rgb(point.ambient, 0x6a6256) && Near(point.fogScaler, -0.01f),
          "set 6463 at time 0: direct, ambient and fog scaler");

    // The time is half-minutes in the low 16 bits (bit 16 is set on every row): stamps 0 and 600 hold the night colours,
    // 720 and 1440 the day's, and halfway between the two the colours are blended.
    const light::LightState day = light::Evaluate(2706, far, 1440.0f);
    Check(day.valid && Rgb(day.direct, 0x888888) && Rgb(day.ambient, 0x6b92ae), "set 6412 at time 1440: the day stamp");
    const light::LightState dawn = light::Evaluate(2706, far, 660.0f);
    Check(dawn.valid && Near(dawn.direct.r, (0x81 + 0x88) / 2.0f / 255.0f, 2e-3f), "set 6412 at time 660: halfway between 600 and 720");

    // One set by its id: the same as the place that selects it (set 6412 is the global light's).
    const light::LightState set = light::EvaluateSet(6412, 1440.0f);
    Check(set.valid && set.paramsId == 6412 && Rgb(set.direct, 0x888888) && Rgb(set.ambient, 0x6b92ae), "EvaluateSet 6412 at 1440: the day stamp");
    Check(Near(set.fogDensity, day.fogDensity) && Near(set.glow, day.glow), "EvaluateSet: LightParams filled as Evaluate's");
    const light::LightState wrapped = light::EvaluateSet(6412, 1440.0f + 2880.0f);
    Check(wrapped.valid && Rgb(wrapped.direct, 0x888888), "EvaluateSet: the time wraps into the day");
    Check(!light::EvaluateSet(4242424, 0.0f).valid, "EvaluateSet: an unknown set is invalid");

    // Zone lights: the polygons of the four districts, at positions taken in the game (x, y, z of the client's world).
    {
        const struct { float p[3]; uint32_t zone, light, params; const char* what; } spots[] = {
            {{-211.0f, 699.0f, -21.0f}, 2601, 13507, 6464, "Vatworks (-211, 699): Blackmarket District"},
            {{-379.6f, 795.6f, -29.1f}, 2601, 13507, 6464, "Vatworks (-379.6, 795.6): Blackmarket District"},
            {{430.1f, 158.8f, 13.1f}, 2603, 13509, 6466, "Blackwater Marina (430.1, 158.8): Hotel Arena District"},
            {{-108.1f, 399.7f, 4.8f}, 2600, 13506, 6463, "Venturewood (-108.1, 399.7): Slums District"},
        };
        for (const auto& spot : spots)
        {
            light::ZoneHit hits[5];
            const uint32_t n = light::ZoneLightsAt(2706, spot.p, light::kZoneMargin, hits, 5);
            bool found = false;
            for (uint32_t i = 0; i < n; ++i)
                found = found || (hits[i].zoneId == spot.zone && hits[i].lightId == spot.light && hits[i].paramsId == spot.params && hits[i].depth > 0.0f);
            Check(found, spot.what);
            const light::LightState at = light::Evaluate(2706, spot.p, 0.0f);
            Check(at.valid && at.lightId == spot.light && at.paramsId == spot.params, "  Evaluate there picks that zone's light and set");
        }
        const float away[3] = {5000.0f, 5000.0f, 0.0f};
        light::ZoneHit none[5];
        Check(light::ZoneLightsAt(2706, away, light::kZoneMargin, none, 5) == 0, "far from every polygon: no zone light");
        uint32_t ids[8];
        Check(light::ZoneLightIds(2706, ids, 8) == 4 && ids[0] == 13506 && ids[3] == 13509, "map 2706's zone lights name Lights 13506 to 13509");
        Check(light::ZoneLightIds(99999, ids, 8) == 0, "a map without zone lights");
        Check(Near(light::ZoneWeight(-50.0f), 0.0f) && Near(light::ZoneWeight(0.0f), 0.5f) && Near(light::ZoneWeight(50.0f), 1.0f) &&
                  Near(light::ZoneWeight(500.0f), 1.0f),
              "the weight: 0 fifty yards outside, 0.5 on the edge, 1 fifty yards inside (the client's BlendZoneLight)");
        // On the edge the zone's colours are half-blended with the global light's (set 6412) : between the two at time 0.
        const float edge[3] = {-63.8f, -100.0f, 0.0f}; // on 2600's polygon side x = -63.8
        const light::LightState e = light::Evaluate(2706, edge, 0.0f);
        Check(e.valid && e.ambient.r > 0.0f, "an edge point evaluates");
    }

    // The rows as the tables hold them, read by field name (what tables/LightTables.cpp joins to the client's own tables).
    {
        const light::LightTables* tables = light::LoadedTables();
        const wxl_db2::Table& lights = *tables->light;
        const wxl_db2::Table& paramsTable = *tables->params;
        const auto coord = [&](const wxl_db2::wdc5::Row& r, size_t i) {
            return std::bit_cast<float>(lights.Value(r, "GameCoords", i));
        };
        Check(lights.Rows().size() == status.lights && paramsTable.Rows().size() == status.params &&
                  (tables->skybox ? tables->skybox->Rows().size() : 0) == status.skyboxes,
              "the tables hold every row the status counts");
        const wxl_db2::wdc5::Row* global13346 = lights.Find(13346);
        const wxl_db2::wdc5::Row* point13506 = lights.Find(13506);
        Check(global13346 && lights.Value(*global13346, "ContinentID") == 2706 && coord(*global13346, 0) == 0.0f &&
                  coord(*global13346, 1) == 0.0f && coord(*global13346, 2) == 0.0f,
              "Light 13346: map 2706's global light (no coordinates)");
        Check(global13346 && lights.Value(*global13346, "LightParamsID", 0) == 6412 &&
                  lights.Value(*global13346, "LightParamsID", 1) == 9 && lights.Value(*global13346, "LightParamsID", 4) == 3,
              "Light 13346: sets 6412 (clear), 9 (underwater), 3 (death)");
        const float start = point13506 ? std::bit_cast<float>(lights.Value(*point13506, "GameFalloffStart")) : 0.0f;
        const float end = point13506 ? std::bit_cast<float>(lights.Value(*point13506, "GameFalloffEnd")) : 0.0f;
        Check(point13506 && Near(coord(*point13506, 0), inside[0]) && Near(coord(*point13506, 1), inside[1]) &&
                  Near(coord(*point13506, 2), inside[2]) && lights.Value(*point13506, "LightParamsID", 0) == 6463 &&
                  end > start && start > 90.0f,
              "Light 13506: its game coordinates, its falloffs in yards, set 6463");

        const wxl_db2::wdc5::Row* p6412 = paramsTable.Find(6412);
        Check(p6412 && Near(std::bit_cast<float>(paramsTable.Value(*p6412, "Glow")), 0.25f) &&
                  paramsTable.Value(*p6412, "Flags") == 256 && paramsTable.Value(*p6412, "LightSkyboxID") == 0,
              "LightParams 6412: glow, flags, no skybox");
        Check(p6412 && set.highlightSky == static_cast<float>(paramsTable.Value(*p6412, "HighlightSky")),
              "LightParams 6412: HighlightSky, an integer column, reaches the state as its value (not its bits read as a float)");

        bool named = tables->skybox && !tables->skybox->Rows().empty();
        if (tables->skybox)
            for (const wxl_db2::wdc5::Row& k : tables->skybox->Rows())
            {
                const char* name = tables->skybox->String(k, "Name");
                named = named && name && tables->skybox->Value(k, "SkyboxFileDataID") != 0;
            }
        Check(named, "LightSkybox: each row a name (a label or a path) and a skybox FileDataID");
    }

    // The row reads wxl.light hands out: every row in file order, by the same columns as above.
    {
        const light::LightTables* tables = light::LoadedTables();
        const wxl_db2::Table& lights = *tables->light;
        const wxl_db2::Table& paramsTable = *tables->params;

        Check(light::LightRows(nullptr, 0) == status.lights && light::ParamsRows(nullptr, 0) == status.params &&
                  light::SkyboxRows(nullptr, 0) == status.skyboxes,
              "the row reads count every row the status counts (no output buffer)");

        std::vector<light::LightRow> lightRows(status.lights);
        Check(light::LightRows(lightRows.data(), static_cast<uint32_t>(lightRows.size())) == status.lights,
              "LightRows returns the table's row count");
        bool sameOrder = lightRows.size() == lights.Rows().size();
        for (size_t i = 0; sameOrder && i < lightRows.size(); ++i)
            sameOrder = lightRows[i].id == lights.Rows()[i].id;
        Check(sameOrder, "LightRows: every row, in file order");
        const auto findLight = [&](uint32_t id) {
            for (const light::LightRow& r : lightRows)
                if (r.id == id) return &r;
            return static_cast<const light::LightRow*>(nullptr);
        };
        const light::LightRow* g = findLight(13346);
        Check(g && g->continentId == 2706 && g->coords[0] == 0.0f && g->coords[1] == 0.0f && g->coords[2] == 0.0f &&
                  g->params[0] == 6412 && g->params[1] == 9 && g->params[4] == 3 && g->params[7] == 0,
              "LightRows 13346: map 2706, no coordinates (the global light), sets 6412, 9 and 3");
        const light::LightRow* p = findLight(13506);
        Check(p && p->continentId == 2706 && Near(p->coords[0], inside[0]) && Near(p->coords[1], inside[1]) &&
                  Near(p->coords[2], inside[2]) && p->falloffEnd > p->falloffStart && p->falloffStart > 90.0f &&
                  p->params[0] == 6463,
              "LightRows 13506: game coordinates, falloffs in yards, set 6463");

        // A short buffer gets the first rows and the full count back.
        light::LightRow two[2];
        Check(light::LightRows(two, 2) == status.lights && two[0].id == lights.Rows()[0].id && two[1].id == lights.Rows()[1].id,
              "LightRows with a short buffer: the first rows written, the full count returned");

        std::vector<light::ParamsRow> paramsRows(status.params);
        Check(light::ParamsRows(paramsRows.data(), static_cast<uint32_t>(paramsRows.size())) == status.params,
              "ParamsRows returns the table's row count");
        const light::ParamsRow* set6412 = nullptr;
        for (const light::ParamsRow& r : paramsRows)
            if (r.id == 6412) set6412 = &r;
        Check(set6412 && Near(set6412->glow, 0.25f) && set6412->flags == 256 && set6412->lightSkyboxId == 0 &&
                  set6412->highlightSky == paramsTable.Value(*paramsTable.Find(6412), "HighlightSky"),
              "ParamsRows 6412: glow, flags, no skybox, HighlightSky raw");
        Check(set6412 && Near(set6412->waterShallowAlpha, global.waterShallowAlpha) &&
                  Near(set6412->oceanDeepAlpha, global.oceanDeepAlpha) && set6412->cloudTypeId == global.cloudTypeId,
              "ParamsRows 6412: the alphas and the cloud type are the ones Evaluate fills");

        const uint32_t skyboxCount = light::SkyboxRows(nullptr, 0);
        std::vector<light::SkyboxRow> skyboxRows(skyboxCount);
        Check(light::SkyboxRows(skyboxRows.data(), skyboxCount) == skyboxCount, "SkyboxRows returns the table's row count");
        bool skyboxesRead = true;
        for (size_t i = 0; skyboxesRead && i < skyboxRows.size(); ++i)
        {
            const light::SkyboxRow& r = skyboxRows[i];
            const wxl_db2::wdc5::Row& row = tables->skybox->Rows()[i];
            const char* name = tables->skybox->String(row, "Name");
            skyboxesRead = r.id == row.id && r.name && name && std::strcmp(r.name, name) == 0 &&
                           r.skyboxFdid == tables->skybox->Value(row, "SkyboxFileDataID") &&
                           r.celestialSkyboxFdid == tables->skybox->Value(row, "CelestialSkyboxFileDataID") &&
                           r.flags == tables->skybox->Value(row, "Flags");
        }
        Check(skyboxesRead, "SkyboxRows: id, name, flags and both FileDataIDs of every row, in file order");
    }

    const light::LightState none = light::Evaluate(99999, far, 0.0f);
    Check(!none.valid, "a map the table does not light");
    return Result();
}
