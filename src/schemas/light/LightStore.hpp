// SPDX-License-Identifier: GPL-3.0-or-later
// The retail lighting tables: the light at a place and time, and the light where the camera is.

#pragma once

#include "LightState.hpp"

#include <cstdint>
#include <string>

namespace wxl_db2::light
{
    constexpr float kDayHalfMinutes = 2880.0f; // light rows are keyed in half-minutes of the day

    struct StoreStatus
    {
        bool loaded = false; // every required table decoded
        bool failed = false; // a required table refused; `error` has the decoder's words
        std::string error;
        uint32_t lights = 0, data = 0, params = 0, skyboxes = 0;
    };

    const StoreStatus& Status();

    /// A ZoneLight polygon covering (or near) a place.
    struct ZoneHit
    {
        uint32_t zoneId = 0;
        uint32_t lightId = 0;
        uint32_t paramsId = 0; // the Light row's clear-weather set
        float depth = 0.0f;    // yards inside the polygon's edge, negative outside
    };

    /// How far outside its polygon a zone light still reaches, and the width of the fade: as the client's own zone lights
    /// (Wow.exe DayNight::FindAndAddZoneLight 0x0077EED0 and BlendZoneLight 0x007EE6B0): weight (margin + depth) / (2 * margin).
    constexpr float kZoneMargin = 50.0f;

    /// The zone lights of `mapId` whose polygon holds (x, y) within `margin` yards and whose height range holds z, at most
    /// `max` in file order. Loads the tables on the first call.
    uint32_t ZoneLightsAt(int mapId, const float* worldPos, float margin, ZoneHit* out, uint32_t max);

    /// The Light ids the zone lights of `mapId` name (at most `max`); returns how many the map has.
    uint32_t ZoneLightIds(int mapId, uint32_t* out, uint32_t max);

    /// A Light row as the table holds it: game coordinates and falloffs in yards (all zero: the map's global light), the
    /// eight LightParams sets (clear, clear underwater, storm, storm underwater, death, three more; 0 none).
    struct LightRow
    {
        uint32_t id = 0;
        int32_t continentId = 0;
        float coords[3] = {};
        float falloffStart = 0.0f, falloffEnd = 0.0f;
        uint32_t params[8] = {};
    };

    /// A LightParams row's columns besides its day curves; the integer columns raw.
    struct ParamsRow
    {
        uint32_t id = 0;
        uint32_t highlightSky = 0, lightSkyboxId = 0, cloudTypeId = 0, flags = 0;
        float glow = 0.0f;
        float waterShallowAlpha = 0.0f, waterDeepAlpha = 0.0f, oceanShallowAlpha = 0.0f, oceanDeepAlpha = 0.0f;
    };

    /// A LightSkybox row; `name` is the table's string (valid while the tables are held, the process's life), often a
    /// label and not a path.
    struct SkyboxRow
    {
        uint32_t id = 0;
        const char* name = "";
        uint32_t flags = 0, skyboxFdid = 0, celestialSkyboxFdid = 0;
    };

    /// The rows of Light, LightParams and LightSkybox in file order (copies and rows of id 0 included), at most `max`
    /// written (`out` may be null, to count); each returns how many the table holds: 0 while the tables do not load, and
    /// for LightSkybox when the data holds none. Loads the tables on the first call.
    uint32_t LightRows(LightRow* out, uint32_t max);
    uint32_t ParamsRows(ParamsRow* out, uint32_t max);
    uint32_t SkyboxRows(SkyboxRow* out, uint32_t max);

    /// The weight of a zone light at a depth: 0 at `margin` yards outside, 0.5 at the edge, 1 at `margin` inside.
    float ZoneWeight(float depth, float margin = kZoneMargin);

    /// The state at (map, world position, time in half-minutes 0..2880); the first call loads the
    /// tables. Invalid when they are absent or hold nothing for the map.
    LightState Evaluate(int mapId, const float* worldPos, float timeHalfMinutes);

    /// The state of one LightParams set at a time of day (no place, no blend). Invalid when the set is unknown.
    LightState EvaluateSet(uint32_t paramsId, float timeHalfMinutes);

    /// The state at the camera at the world's time of day, refreshed once a frame: CurrentAt the camera.
    const LightState& Current();

    /// What Current() answers on `mapId` at (world position, time in half-minutes): the Light the map is locked to
    /// (SetMapLock) when it is locked, else Evaluate's answer.
    LightState CurrentAt(int mapId, const float* worldPos, float timeHalfMinutes);

    /// Locks `mapId` to Light `lightId`: CurrentAt on that map is the Light's clear set at full weight wherever the place,
    /// as if always inside its inner radius, no other Light and no zone light blended. `lightId` 0 clears the map's lock.
    /// False, and the map left unlocked, when the tables hold no Light of that id on that map with a set that has day
    /// rows. Evaluate is not changed by a lock. Loads the tables on the first call.
    bool SetMapLock(int mapId, uint32_t lightId);

    /// The Light `mapId` is locked to; 0: none.
    uint32_t MapLock(int mapId);

    /// Current() evaluates as this map id instead of the live one (negative: the live map).
    void SetMapOverride(int mapId);
    int MapOverride();

    /// Current() holds this time of day instead of the world clock (negative: the world clock).
    void SetTimeOverride(float timeHalfMinutes);
    float TimeOverride();

    /// The world's time of day in half-minutes.
    float WorldTimeHalfMinutes();

    /// Registers the per-frame refresh of Current().
    void InstallRefresh();
}
