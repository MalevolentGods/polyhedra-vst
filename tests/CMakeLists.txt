# Test suites. Family pattern: plain main() binaries per suite, registered
# with CTest. Every suite below is written test-first per tasks.md.

add_custom_target(polyhedra_unit_tests)

function(polyhedra_suite name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests/support")
  target_link_libraries(${name} PRIVATE polyhedra_core)
  polyhedra_warnings(${name})
  add_test(NAME ${name} COMMAND ${name})
  if(ARGV1 MATCHES "^unit/")
    add_dependencies(polyhedra_unit_tests ${name})
    set_tests_properties(${name} PROPERTIES LABELS unit)
  endif()
  set_tests_properties(${name} PROPERTIES ENVIRONMENT "SRC_DIR=${PROJECT_SOURCE_DIR}")
endfunction()

# Foundational (Phase 2)
polyhedra_suite(CoreBuildTests unit/CoreBuildTests.cpp)
polyhedra_suite(ParameterRegistryTests unit/ParameterRegistryTests.cpp)
polyhedra_suite(EngineConfigTests unit/EngineConfigTests.cpp)
polyhedra_suite(MeterTests unit/MeterTests.cpp)

# User Story 1 (Phase 3)
polyhedra_suite(PerformanceTests reference/PerformanceTests.cpp)
polyhedra_suite(ParityTests reference/ParityTests.cpp)
polyhedra_suite(VoiceRouterTests unit/VoiceRouterTests.cpp)
polyhedra_suite(LifecycleTests integration/LifecycleTests.cpp)
polyhedra_suite(RateSweepTests reference/RateSweepTests.cpp)

# User Story 2 (Phase 4)
polyhedra_suite(ParameterMappingTests unit/ParameterMappingTests.cpp)
polyhedra_suite(SectionDepthTests unit/SectionDepthTests.cpp)
polyhedra_suite(CharacterTests reference/CharacterTests.cpp)
polyhedra_suite(CompletenessTests reference/CompletenessTests.cpp)

# User Story 3 (Phase 5)
polyhedra_suite(StateSerializationTests unit/StateSerializationTests.cpp)
polyhedra_suite(PortablePresetTests unit/PortablePresetTests.cpp)
polyhedra_suite(PresetBankTests unit/PresetBankTests.cpp)
polyhedra_suite(FactoryBankTests unit/FactoryBankTests.cpp)

# User Story 4 (Phase 6)
polyhedra_suite(MidiMappingTests unit/MidiMappingTests.cpp)
polyhedra_suite(VoiceStealTests unit/VoiceStealTests.cpp)

# User Story 5 (Phase 7)
polyhedra_suite(EditorLayoutTests unit/EditorLayoutTests.cpp)

polyhedra_suite(ProcessorTests integration/ProcessorTests.cpp)
target_link_libraries(ProcessorTests PRIVATE polyhedra_vst3_lib sdk_hosting)
polyhedra_suite(EditorTests integration/EditorTests.cpp)
target_link_libraries(EditorTests PRIVATE polyhedra_vst3_lib)
polyhedra_suite(ModuleTests integration/ModuleTests.cpp)
if(APPLE)
  add_test(NAME MacOSBundleTests COMMAND /bin/bash
    "${CMAKE_CURRENT_SOURCE_DIR}/check-macos-bundle.sh" "$<TARGET_BUNDLE_DIR:Polyhedra>")
  set_source_files_properties(integration/ModuleTests.cpp PROPERTIES
    LANGUAGE OBJCXX COMPILE_OPTIONS "-fobjc-arc")
endif()
target_link_libraries(ModuleTests PRIVATE sdk_hosting)
target_compile_definitions(ModuleTests PRIVATE POLYHEDRA_BUNDLE="${CMAKE_BINARY_DIR}/Polyhedra.vst3")
add_dependencies(ModuleTests Polyhedra)

target_compile_definitions(ModuleTests PRIVATE EXPECTED_VERSION="${POLYHEDRA_VERSION}")
