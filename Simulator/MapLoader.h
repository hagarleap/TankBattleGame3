#pragma once
#include <memory>
#include <string>
#include <vector>
#include <optional>

// common
#include "common/SatelliteView.h"

struct MapBundle {
  std::shared_ptr<SatelliteView> view; // ready-to-use snapshot
  std::string name;                    // filename only
  size_t width = 0;
  size_t height = 0;
  size_t max_steps = 0;
  size_t num_shells = 0;
};

// Parse entire file, fix common issues, write "<stem>_map_errors.txt" next to map.
// Returns std::nullopt on fatal errors (bad file, bad header, invalid dims).
std::optional<MapBundle> MapLoader_load(const std::string& mapPath, bool verbose=false);
