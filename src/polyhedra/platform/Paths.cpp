// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/platform/Paths.h"

#include <filesystem>

#if defined(_WIN32)
#include <cstdlib>
#else
#include <cstdlib>
#endif

namespace polyhedra::platform {
namespace {

namespace fs = std::filesystem;

std::string homeDirectory() {
  const char* home = std::getenv("HOME");
#if defined(_WIN32)
  if (!home || !*home) home = std::getenv("APPDATA");
  if (!home || !*home) home = "C:\\Users\\Public";
#else
  if (!home || !*home) home = "/tmp";
#endif
  return home;
}

}  // namespace

std::string applicationDataDirectory() {
#if defined(_WIN32)
  const char* appdata = std::getenv("APPDATA");
  const std::string root = (appdata && *appdata) ? appdata : homeDirectory();
  return (fs::path(root) / "Malevolent Gods" / "Polyhedra").string();
#else
  return (fs::path(homeDirectory()) / "Library" / "Application Support" /
          "Malevolent Gods" / "Polyhedra").string();
#endif
}

std::string userPresetDirectory() {
  const fs::path directory = fs::path(applicationDataDirectory()) / "Presets";
  std::error_code error;
  fs::create_directories(directory, error);
  return directory.string();
}

}  // namespace polyhedra::platform