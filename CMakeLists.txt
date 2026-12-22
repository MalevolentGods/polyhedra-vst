cmake_minimum_required(VERSION 3.27.6)
include(cmake/Dependencies.cmake)
if(CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Qualification architecture")
  set(CMAKE_OSX_DEPLOYMENT_TARGET "${POLYHEDRA_DEPLOYMENT_TARGET}" CACHE STRING "Deployment baseline")
endif()
set(POLYHEDRA_SOURCE_VERSION "0.3.0")
if(DEFINED POLYHEDRA_RELEASE_VERSION)
  set(POLYHEDRA_SOURCE_VERSION "${POLYHEDRA_RELEASE_VERSION}")
endif()
project(POLYHEDRA VERSION ${POLYHEDRA_SOURCE_VERSION} LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/verify-pins.py"
  --sources-only COMMAND_ERROR_IS_FATAL ANY)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(WIN32)
  include(cmake/Windows.cmake)
else()
  include(cmake/Apple.cmake)
endif()

include(cmake/Vst3Sdk.cmake)
# The SDK uses platform-specific packing pragmas in its public interfaces.
include_directories(SYSTEM "${SDK_ROOT}")
add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Host-independent Elements core (constitution Principle I).
# Pristine sources are compiled unmodified; first-party core code composes
# them and never leaks host/GUI concepts.
# ---------------------------------------------------------------------------
set(ELEMENTS_DIR "${POLYHEDRA_ELEMENTS_DIR}/elements")
set(ELEMENTS_DSP_SOURCES
  "${ELEMENTS_DIR}/dsp/exciter.cc"
  "${ELEMENTS_DIR}/dsp/multistage_envelope.cc"
  "${ELEMENTS_DIR}/dsp/ominous_voice.cc"
  "${ELEMENTS_DIR}/dsp/part.cc"
  "${ELEMENTS_DIR}/dsp/resonator.cc"
  "${ELEMENTS_DIR}/dsp/string.cc"
  "${ELEMENTS_DIR}/dsp/tube.cc"
  "${ELEMENTS_DIR}/dsp/voice.cc")
# fx/diffuser and fx/reverb are header-only in the pristine tree.
set(ELEMENTS_RESOURCES_SOURCES
  "${ELEMENTS_DIR}/resources.cc")
set(STMLIB_SOURCES
  "${POLYHEDRA_STMLIB_DIR}/stmlib/dsp/units.cc")

# Firmware assumes one global noise source. Keep its algorithm unchanged and
# isolate the working seed per audio thread. Engine saves it per instance.
function(polyhedra_adapter root header original replacement)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${root}/${header}")
  file(READ "${root}/${header}" source)
  string(REPLACE "${original}" "${replacement}" adapted "${source}")
  if(adapted STREQUAL source)
    message(FATAL_ERROR "${header} changed, review the host adapter")
  endif()
  if(header STREQUAL "elements/dsp/ominous_voice.h")
    # Convert negative FM offsets through signed integers before wrapping.
    set(source "${adapted}")
    string(REPLACE "static_cast<uint32_t>(fm * 2147483648.0f)"
      "static_cast<uint32_t>(static_cast<int64_t>(fm * 2147483648.0f))" adapted "${source}")
    if(adapted STREQUAL source)
      message(FATAL_ERROR "Review the FM phase conversion")
    endif()
  endif()
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/adapter/${header}"
    CONTENT "${adapted}" @ONLY)
endfunction()

polyhedra_adapter("${POLYHEDRA_STMLIB_DIR}" stmlib/utils/random.h
  "static uint32_t rng_state_;" "static inline thread_local uint32_t rng_state_ = 0x21;")
# Re-arm the firmware gate detector on steals without consuming a dummy
# sample, advancing the noise sequence or resetting the ringing resonator.
foreach(voice IN ITEMS voice ominous_voice)
  polyhedra_adapter("${POLYHEDRA_ELEMENTS_DIR}" "elements/dsp/${voice}.h"
    "  inline uint8_t GetGateFlags(bool gate_in) {"
    " public:\n  void Retrigger() { previous_gate_ = false; }\n private:\n  inline uint8_t GetGateFlags(bool gate_in) {")
  set_source_files_properties("${ELEMENTS_DIR}/dsp/${voice}.cc"
    PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/adapter/elements/dsp/${voice}.h")
endforeach()
add_library(elements_pristine STATIC ${ELEMENTS_DSP_SOURCES} ${ELEMENTS_RESOURCES_SOURCES} ${STMLIB_SOURCES})
target_include_directories(elements_pristine PUBLIC
  "${CMAKE_CURRENT_BINARY_DIR}/adapter"
  "${POLYHEDRA_ELEMENTS_DIR}" "${POLYHEDRA_STMLIB_DIR}")
# Family convention (MARBLS): pristine DSP compiles with TEST=1 so stmlib's
# firmware-only ARM inline asm is bypassed in favor of its pure-C++ paths.
target_compile_definitions(elements_pristine PUBLIC TEST=1)

# First-party core: parameter registry, engine facade, voice routing, metering,
# state codec, portable presets, banks, platform paths.
add_library(polyhedra_core STATIC
  src/polyhedra/core/Engine.cpp
  src/polyhedra/core/AdapterSampleRate.cpp
  src/polyhedra/core/VoiceRouter.cpp
  src/polyhedra/core/Meter.cpp
  src/polyhedra/presets/StateCodec.cpp
  src/polyhedra/presets/PortablePreset.cpp
  src/polyhedra/presets/PresetBank.cpp
  src/polyhedra/presets/Sha256.cpp
  src/polyhedra/presets/FactoryPresets.cpp
  src/polyhedra/platform/Paths.cpp
  src/polyhedra/plugin/PluginState.cpp)
target_include_directories(polyhedra_core PUBLIC "${PROJECT_SOURCE_DIR}/src" "${SDK_ROOT}")
target_link_libraries(polyhedra_core PUBLIC elements_pristine)
if(WIN32)
  target_link_libraries(polyhedra_core PUBLIC bcrypt)
endif()

# ---------------------------------------------------------------------------
# VST3 shell + JUCE editor (thin adapter, no DSP).
# ---------------------------------------------------------------------------
add_library(polyhedra_ui STATIC
  src/polyhedra/ui/InstrumentStyle.cpp
  src/polyhedra/ui/PluginEditor.cpp
  src/polyhedra/ui/PresetBrowser.cpp)
if(APPLE)
  target_sources(polyhedra_ui PRIVATE src/polyhedra/ui/PluginView.mm)
  set_source_files_properties(src/polyhedra/ui/PluginView.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
  target_sources(polyhedra_ui PRIVATE src/polyhedra/ui/WindowsView.cpp)
  if(MSVC)
    set_source_files_properties(
      "${POLYHEDRA_JUCE_DIR}/modules/juce_events/juce_events.cpp"
      PROPERTIES COMPILE_OPTIONS "/clang:-Wno-cast-function-type-mismatch")
    set_source_files_properties(
      "${POLYHEDRA_JUCE_DIR}/modules/juce_graphics/juce_graphics_Harfbuzz.cpp"
      PROPERTIES COMPILE_OPTIONS "/FI${PROJECT_SOURCE_DIR}/src/polyhedra/ui/WindowsHarfbuzzMath.h")
  endif()
endif()
target_include_directories(polyhedra_ui PUBLIC
  "${PROJECT_SOURCE_DIR}/src" "${POLYHEDRA_JUCE_DIR}/modules" "${SDK_ROOT}")
target_link_libraries(polyhedra_ui PRIVATE juce::juce_gui_basics)
target_compile_definitions(polyhedra_ui PUBLIC
  JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_compile_definitions(polyhedra_ui PUBLIC $<$<CONFIG:Debug>:DEBUG=1>)
target_link_libraries(polyhedra_ui PUBLIC polyhedra_core)

add_library(polyhedra_vst3_lib STATIC
  src/polyhedra/plugin/PluginFactory.cpp
  src/polyhedra/plugin/Vst3Processor.cpp
  src/polyhedra/plugin/Vst3Controller.cpp
  src/polyhedra/plugin/MidiInput.cpp
  src/polyhedra/plugin/Parameters.cpp)
target_include_directories(polyhedra_vst3_lib PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(polyhedra_vst3_lib PUBLIC sdk polyhedra_ui polyhedra_core)

# Local candidate only. Building never copies into a user's plugin directory.
add_library(Polyhedra MODULE src/polyhedra/plugin/PluginFactory.cpp)
target_link_libraries(Polyhedra PRIVATE polyhedra_vst3_lib)
target_compile_definitions(polyhedra_vst3_lib PUBLIC POLYHEDRA_PLUGIN_VERSION="${PROJECT_VERSION}")
if(WIN32)
  polyhedra_windows_bundle(Polyhedra)
else()
  target_sources(Polyhedra PRIVATE "${SDK_ROOT}/public.sdk/source/main/macmain.cpp")
  set_target_properties(Polyhedra PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION vst3
    PREFIX "" SUFFIX "" MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/cmake/PluginInfo.plist.in")
  set(polyhedra_pkginfo "${CMAKE_CURRENT_BINARY_DIR}/PkgInfo")
  file(GENERATE OUTPUT "${polyhedra_pkginfo}" CONTENT "BNDL????")
  set_source_files_properties("${polyhedra_pkginfo}" PROPERTIES MACOSX_PACKAGE_LOCATION ".")
  target_sources(Polyhedra PRIVATE "${polyhedra_pkginfo}")
  add_custom_command(TARGET Polyhedra POST_BUILD
    COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:Polyhedra>"
    VERBATIM COMMENT "Ad-hoc signing the local test bundle")
endif()

enable_testing()

# Strict warnings on first-party targets only (constitution; pristine
# third-party code compiles untouched without -Werror).
function(polyhedra_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
  endif()
endfunction()

polyhedra_warnings(polyhedra_core)
polyhedra_warnings(polyhedra_ui)
polyhedra_warnings(polyhedra_vst3_lib)
polyhedra_warnings(Polyhedra)

# The plugin bundle embeds its own JUCE; hide all symbols so the plugin's
# JUCE static state never coalesces with the host's JUCE (two JUCE instances
# in one process would otherwise share the glyph cache and crash).
if(APPLE)
  target_compile_options(polyhedra_ui PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
  set_property(TARGET Polyhedra APPEND PROPERTY LINK_DEPENDS
    "${PROJECT_SOURCE_DIR}/cmake/PolyhedraExports.map")
  target_link_options(Polyhedra PRIVATE "-Wl,-exported_symbols_list,${PROJECT_SOURCE_DIR}/cmake/PolyhedraExports.map")
  target_compile_options(polyhedra_core PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
  target_compile_options(polyhedra_vst3_lib PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
endif()

add_subdirectory(tests)