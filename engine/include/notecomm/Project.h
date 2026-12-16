#pragma once
// Save/load for projects (.mdm), generation presets (.mdmpreset) and drum maps (.mdmap).
#include <string>

#include "notecomm/DrumMap.h"
#include "notecomm/Json.h"
#include "notecomm/Song.h"

namespace nc {

constexpr int kProjectVersion = 1;

Json settingsToJson(const GenerationSettings& s);
GenerationSettings settingsFromJson(const Json& j);          // missing fields keep defaults
Json controlsToJson(const PerformanceControls& c);
PerformanceControls controlsFromJson(const Json& j, const PerformanceControls& defaults = {});

Json songToJson(const Song& song, const DrumMap* customMap = nullptr);
Song songFromJson(const Json& j, DrumMap* customMapOut = nullptr, bool* hasCustomMap = nullptr);

// File helpers. Throw std::runtime_error (or JsonError) with a readable message.
void saveTextFile(const std::string& path, const std::string& text);
std::string loadTextFile(const std::string& path);
void saveProject(const std::string& path, const Song& song, const DrumMap* customMap = nullptr);
Song loadProject(const std::string& path, DrumMap* customMapOut = nullptr, bool* hasCustomMap = nullptr);
void savePreset(const std::string& path, const std::string& name, const GenerationSettings& s);
GenerationSettings loadPreset(const std::string& path, std::string* nameOut = nullptr);
void saveDrumMap(const std::string& path, const DrumMap& map);
DrumMap loadDrumMap(const std::string& path);

}  // namespace nc
