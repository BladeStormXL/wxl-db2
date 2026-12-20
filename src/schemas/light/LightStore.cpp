// SPDX-License-Identifier: GPL-3.0-or-later
// Picking the light for a place and time, and keeping the camera's light current each frame (a locked map's one Light).

#include "LightStore.hpp"

#include "LightBlend.hpp"
#include "LightTables.hpp"

#include "wxl/Listener.hpp"
#include "wxl/Log.hpp"
#include "wxl/game/Binding.hpp"
#include "wxl/offsets/DayNight.hpp"
#include "wxl/offsets/World.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <iterator>
#include <unordered_map>

using namespace wxl;

namespace wxl_db2::light
{
    namespace
    {
        namespace off = offsets;

        constexpr size_t kDayProgressField = 0x4; // DayNight info: the day's progress, 0..1

        /// How much a point light covers `pos`: 1 inside its falloff start, fading to 0 at its end.
        float Weight(const LightPoint& point, const float* pos)
        {
            const float dx = pos[0] - point.x, dy = pos[1] - point.y, dz = pos[2] - point.z;
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d <= point.falloffStart) return 1.0f;
            if (d < point.falloffEnd && point.falloffEnd > point.falloffStart)
                return 1.0f - (d - point.falloffStart) / (point.falloffEnd - point.falloffStart);
            return 0.0f;
        }

        /// The depth of (x, y) in a polygon: yards to the nearest edge, positive inside, negative outside.
        float PolygonDepth(const ZonePolygon& zone, float x, float y)
        {
            bool inside = false;
            float best = 3.4e38f;
            const size_t n = zone.points.size();
            for (size_t i = 0, j = n - 1; i < n; j = i++)
            {
                const auto [ax, ay] = zone.points[i];
                const auto [bx, by] = zone.points[j];
                if ((ay > y) != (by > y) && x < (bx - ax) * (y - ay) / (by - ay) + ax) inside = !inside;
                const float ex = bx - ax, ey = by - ay;
                const float len2 = ex * ex + ey * ey;
                float t = len2 > 0.0f ? ((x - ax) * ex + (y - ay) * ey) / len2 : 0.0f;
                t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
                const float dx = x - (ax + t * ex), dy = y - (ay + t * ey);
                best = std::fmin(best, std::sqrt(dx * dx + dy * dy));
            }
            return inside ? best : -best;
        }

        LightState g_current;
        int g_mapOverride = -1;
        float g_timeOverride = -1.0f;

        /// A map lit by one Light everywhere (SetMapLock): the Light and its clear set.
        struct MapLockEntry
        {
            uint32_t lightId = 0;
            uint32_t paramsId = 0;
        };
        std::unordered_map<int, MapLockEntry> g_locks;

        /// The locked Light's clear set at a time of day: the state inside its inner radius, nothing blended over it.
        LightState EvaluateLocked(const LightTables& tables, const MapLockEntry& lock, float timeHalfMinutes)
        {
            LightState out;
            const float time = std::fmod(std::fmax(timeHalfMinutes, 0.0f), kDayHalfMinutes);
            if (!EvaluateParams(tables, lock.paramsId, time, out)) return out;
            out.lightId = lock.lightId;
            FillFromParams(tables, out);
            out.valid = true;
            return out;
        }

        void RefreshCurrent()
        {
            const int liveMap = *reinterpret_cast<const int*>(off::s_mapId);
            if (liveMap < 0)
            {
                g_current = LightState{};
                return;
            }
            float pos[3];
            std::memcpy(pos, reinterpret_cast<const void*>(off::World::s_currentWorldPos), sizeof(pos));
            const float time = g_timeOverride >= 0.0f ? g_timeOverride : WorldTimeHalfMinutes();
            g_current = CurrentAt(g_mapOverride >= 0 ? g_mapOverride : liveMap, pos, time);
        }
    }

    float ZoneWeight(float depth, float margin)
    {
        const float w = (margin + depth) / (2.0f * margin);
        return w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
    }

    uint32_t ZoneLightsAt(int mapId, const float* worldPos, float margin, ZoneHit* out, uint32_t max)
    {
        const LightTables* tables = LoadedTables();
        if (!tables || !out) return 0;
        const auto zones = tables->zonesByMap.find(mapId);
        if (zones == tables->zonesByMap.end()) return 0;
        uint32_t count = 0;
        for (const ZonePolygon& zone : zones->second)
        {
            if (count >= max) break;
            if (worldPos[2] < zone.minZ || worldPos[2] > zone.maxZ) continue;
            if (worldPos[0] < zone.minX - margin || worldPos[0] > zone.maxX + margin || worldPos[1] < zone.minY - margin ||
                worldPos[1] > zone.maxY + margin)
                continue;
            const float depth = PolygonDepth(zone, worldPos[0], worldPos[1]);
            if (depth <= -margin) continue;
            out[count++] = { zone.id, zone.lightId, zone.paramsId, depth };
        }
        return count;
    }

    uint32_t ZoneLightIds(int mapId, uint32_t* out, uint32_t max)
    {
        const LightTables* tables = LoadedTables();
        if (!tables) return 0;
        const auto zones = tables->zonesByMap.find(mapId);
        if (zones == tables->zonesByMap.end()) return 0;
        uint32_t count = 0;
        for (const ZonePolygon& zone : zones->second)
        {
            if (out && count < max) out[count] = zone.lightId;
            ++count;
        }
        return count;
    }

    uint32_t LightRows(LightRow* out, uint32_t max)
    {
        const LightTables* tables = LoadedTables();
        if (!tables) return 0;
        const Table& t = *tables->light;
        const size_t continent = t.FieldIndex("ContinentID");
        const size_t coords = t.FieldIndex("GameCoords");
        const size_t start = t.FieldIndex("GameFalloffStart");
        const size_t end = t.FieldIndex("GameFalloffEnd");
        const size_t params = t.FieldIndex("LightParamsID");
        uint32_t count = 0;
        for (const wdc5::Row& row : t.Rows())
        {
            if (out && count < max)
            {
                LightRow& r = out[count];
                r.id = row.id;
                r.continentId = static_cast<int32_t>(t.Value(row, continent));
                for (size_t i = 0; i < std::size(r.coords); ++i) r.coords[i] = std::bit_cast<float>(t.Value(row, coords, i));
                r.falloffStart = std::bit_cast<float>(t.Value(row, start));
                r.falloffEnd = std::bit_cast<float>(t.Value(row, end));
                for (size_t i = 0; i < std::size(r.params); ++i) r.params[i] = t.Value(row, params, i);
            }
            ++count;
        }
        return count;
    }

    uint32_t ParamsRows(ParamsRow* out, uint32_t max)
    {
        const LightTables* tables = LoadedTables();
        if (!tables) return 0;
        const Table& t = *tables->params;
        const size_t highlight = t.FieldIndex("HighlightSky");
        const size_t skybox = t.FieldIndex("LightSkyboxID");
        const size_t cloud = t.FieldIndex("CloudTypeID");
        const size_t flags = t.FieldIndex("Flags");
        const size_t glow = t.FieldIndex("Glow");
        const size_t alphas[4] = { t.FieldIndex("WaterShallowAlpha"), t.FieldIndex("WaterDeepAlpha"),
                                   t.FieldIndex("OceanShallowAlpha"), t.FieldIndex("OceanDeepAlpha") };
        uint32_t count = 0;
        for (const wdc5::Row& row : t.Rows())
        {
            if (out && count < max)
            {
                ParamsRow& r = out[count];
                r.id = row.id;
                r.highlightSky = t.Value(row, highlight);
                r.lightSkyboxId = t.Value(row, skybox);
                r.cloudTypeId = t.Value(row, cloud);
                r.flags = t.Value(row, flags);
                r.glow = std::bit_cast<float>(t.Value(row, glow));
                r.waterShallowAlpha = std::bit_cast<float>(t.Value(row, alphas[0]));
                r.waterDeepAlpha = std::bit_cast<float>(t.Value(row, alphas[1]));
                r.oceanShallowAlpha = std::bit_cast<float>(t.Value(row, alphas[2]));
                r.oceanDeepAlpha = std::bit_cast<float>(t.Value(row, alphas[3]));
            }
            ++count;
        }
        return count;
    }

    uint32_t SkyboxRows(SkyboxRow* out, uint32_t max)
    {
        const LightTables* tables = LoadedTables();
        if (!tables || !tables->skybox) return 0;
        const Table& t = *tables->skybox;
        const size_t name = t.FieldIndex("Name");
        const size_t flags = t.FieldIndex("Flags");
        const size_t fdid = t.FieldIndex("SkyboxFileDataID");
        const size_t celestial = t.FieldIndex("CelestialSkyboxFileDataID");
        uint32_t count = 0;
        for (const wdc5::Row& row : t.Rows())
        {
            if (out && count < max)
            {
                SkyboxRow& r = out[count];
                r.id = row.id;
                const char* text = t.String(row, name);
                r.name = text ? text : "";
                r.flags = t.Value(row, flags);
                r.skyboxFdid = t.Value(row, fdid);
                r.celestialSkyboxFdid = t.Value(row, celestial);
            }
            ++count;
        }
        return count;
    }

    LightState Evaluate(int mapId, const float* worldPos, float timeHalfMinutes)
    {
        LightState out;
        const LightTables* tables = LoadedTables();
        if (!tables || mapId < 0) return out;
        const auto points = tables->pointsByMap.find(mapId);
        if (points == tables->pointsByMap.end()) return out;

        // The strongest point light, and the map's global light.
        const LightPoint* best = nullptr;
        const LightPoint* global = nullptr;
        float bestWeight = 0.0f;
        const auto zones = tables->zonesByMap.find(mapId);
        for (const LightPoint& point : points->second)
        {
            // A Light a ZoneLight names is lit by its polygon, not by a sphere.
            if (zones != tables->zonesByMap.end() &&
                std::any_of(zones->second.begin(), zones->second.end(), [&](const ZonePolygon& z) { return z.lightId == point.id; }))
                continue;
            if (point.global)
            {
                global = &point;
                continue;
            }
            const float w = Weight(point, worldPos);
            if (w > bestWeight)
            {
                bestWeight = w;
                best = &point;
            }
        }

        const float time = std::fmod(std::fmax(timeHalfMinutes, 0.0f), kDayHalfMinutes);
        if (bestWeight >= 1.0f || (bestWeight > 0.0f && !global))
        {
            if (!EvaluateParams(*tables, best->paramsId, time, out)) return out;
            out.lightId = best->id;
        }
        else if (bestWeight > 0.0f)
        {
            // Inside a falloff ring: the point light fades in over the global one.
            if (!EvaluateParams(*tables, global->paramsId, time, out)) return out;
            out.lightId = global->id;
            LightState zone;
            if (EvaluateParams(*tables, best->paramsId, time, zone))
            {
                LerpState(out, zone, bestWeight);
                if (bestWeight >= 0.5f)
                {
                    out.lightId = best->id;
                    out.paramsId = best->paramsId;
                }
            }
        }
        else if (global)
        {
            if (!EvaluateParams(*tables, global->paramsId, time, out)) return out;
            out.lightId = global->id;
        }
        else
        {
            return out;
        }

        // The map's zone lights over it, one after the other as the client blends its own: weight (margin + depth) / 100.
        ZoneHit hits[5];
        const uint32_t hitCount = ZoneLightsAt(mapId, worldPos, kZoneMargin, hits, 5);
        float strongest = 0.0f;
        for (uint32_t i = 0; i < hitCount; ++i)
        {
            const float w = ZoneWeight(hits[i].depth);
            LightState zone;
            if (w <= 0.0f || !EvaluateParams(*tables, hits[i].paramsId, time, zone)) continue;
            LerpState(out, zone, w);
            if (w > strongest && w >= 0.5f)
            {
                strongest = w;
                out.lightId = hits[i].lightId;
                out.paramsId = hits[i].paramsId;
            }
        }

        FillFromParams(*tables, out);
        out.valid = true;
        return out;
    }

    LightState EvaluateSet(uint32_t paramsId, float timeHalfMinutes)
    {
        LightState out;
        const LightTables* tables = LoadedTables();
        if (!tables) return out;
        const float time = std::fmod(std::fmax(timeHalfMinutes, 0.0f), kDayHalfMinutes);
        if (!EvaluateParams(*tables, paramsId, time, out)) return out;
        FillFromParams(*tables, out);
        out.valid = true;
        return out;
    }

    float WorldTimeHalfMinutes()
    {
        const auto* info = reinterpret_cast<const uint8_t*>(game::Native<off::DayNight::GetInfoFn>(off::DayNight::GetInfo)());
        if (!info) return 0.0f;
        float progress = 0.0f;
        std::memcpy(&progress, info + kDayProgressField, sizeof(progress));
        return progress * kDayHalfMinutes;
    }

    const LightState& Current() { return g_current; }

    LightState CurrentAt(int mapId, const float* worldPos, float timeHalfMinutes)
    {
        const auto lock = g_locks.find(mapId);
        if (lock != g_locks.end())
            if (const LightTables* tables = LoadedTables()) return EvaluateLocked(*tables, lock->second, timeHalfMinutes);
        return Evaluate(mapId, worldPos, timeHalfMinutes);
    }

    bool SetMapLock(int mapId, uint32_t lightId)
    {
        const bool wasLocked = g_locks.erase(mapId) != 0;
        if (!lightId)
        {
            if (wasLocked) Log::Info("lightdb: map {} unlocked: Current follows the Lights around the camera", mapId);
            return true;
        }
        const LightTables* tables = LoadedTables();
        if (!tables)
        {
            Log::Warn("lightdb: map {} not locked to Light {}: the lighting tables are not loaded", mapId, lightId);
            return false;
        }
        const LightPoint* found = nullptr;
        if (const auto points = tables->pointsByMap.find(mapId); points != tables->pointsByMap.end())
            for (const LightPoint& point : points->second)
                if (point.id == lightId) found = &point;
        const auto curve = found ? tables->dayCurves.find(found->paramsId) : tables->dayCurves.end();
        if (!found || curve == tables->dayCurves.end() || curve->second.empty())
        {
            Log::Warn("lightdb: map {} not locked to Light {}: the tables hold no such Light on that map with a set of day "
                      "rows; Current follows the Lights around the camera",
                      mapId, lightId);
            return false;
        }
        g_locks[mapId] = MapLockEntry{ lightId, found->paramsId };
        Log::Info("lightdb: map {} locked to Light {}: Current answers its clear set {} at full weight everywhere on the map "
                  "(no other Light, no zone light blended)",
                  mapId, lightId, found->paramsId);
        return true;
    }

    uint32_t MapLock(int mapId)
    {
        const auto lock = g_locks.find(mapId);
        return lock != g_locks.end() ? lock->second.lightId : 0;
    }

    void SetMapOverride(int mapId) { g_mapOverride = mapId; }
    int MapOverride() { return g_mapOverride; }
    void SetTimeOverride(float timeHalfMinutes) { g_timeOverride = timeHalfMinutes; }
    float TimeOverride() { return g_timeOverride; }

    void InstallRefresh() { On<Frame>([] { RefreshCurrent(); }); }
}
