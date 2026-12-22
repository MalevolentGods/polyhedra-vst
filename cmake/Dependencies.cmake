# Exact pins for reproducible builds (constitution: versioned, reproducible
# third-party dependencies; no configure-time fetch). Sources are vendored.
# The JUCE / VST3 SDK / stmlib pins match the MARBLS family qualification set;
# the eurorack pin is the last commit touching the Elements module.
set(POLYHEDRA_PIN_JUCE "654bdbc7a9db0dae90849b44abe91f339e9f0768")
set(POLYHEDRA_PIN_ELEMENTS_EURORACK "f4cfa7697095a28d292bff758beb51deb49b5a86")
set(POLYHEDRA_PIN_STMLIB_PRISTINE "e3bd7c9cc00e4364166f9905c0509b6ffd0535ec")

set(POLYHEDRA_PIN_CMAKE "3.27.6")
set(POLYHEDRA_PIN_APPLECLANG "21.0.0")
set(POLYHEDRA_PIN_CMAKE_COMPILER_VERSION "21.0.0.210005.3.3")
set(POLYHEDRA_PIN_COMPILER_BUILD "clang-2100.5.3.3")
set(POLYHEDRA_PIN_SDK_VERSION "27.3")
set(POLYHEDRA_PIN_SDK_BUILD "27C105")
set(POLYHEDRA_DEPLOYMENT_TARGET "14.0")

set(POLYHEDRA_JUCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/JUCE")
set(POLYHEDRA_VST3_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/vst3sdk")
set(POLYHEDRA_ELEMENTS_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/elements-pristine")
set(POLYHEDRA_STMLIB_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/stmlib-pristine")