# Native candidates use clang-cl and Microsoft's x64 ABI. The opt-in cross
# check only exercises compilation and linking on the Mac.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$")
  message(FATAL_ERROR "POLYHEDRA requires a Windows x64 toolchain")
endif()
if(POLYHEDRA_CROSS_CHECK AND CMAKE_CROSSCOMPILING AND MINGW)
  add_compile_options(-ffp-contract=off -fno-fast-math -fms-extensions)
  add_link_options(-static)
elseif(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_GENERATOR STREQUAL "Ninja")
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /bigobj /clang:-ffp-contract=off /clang:-fno-fast-math)
  add_link_options(/STACK:8388608)
else()
  message(FATAL_ERROR "Use the Windows x64 preset in an x64 developer shell")
endif()
set(JUCE_MODULES_ONLY ON CACHE BOOL "Build JUCE modules without juceaide")
add_compile_definitions(_USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS NOMINMAX= WIN32_LEAN_AND_MEAN UNICODE _UNICODE _WIN32_WINNT=_WIN32_WINNT_WIN10)

# Warnings-as-errors is applied per first-party target (polyhedra_warnings
# in the root CMakeLists); pristine third-party code compiles without it.

function(polyhedra_windows_bundle target)
  target_sources(${target} PRIVATE "${SDK_ROOT}/public.sdk/source/main/dllmain.cpp")
  set_target_properties(${target} PROPERTIES PREFIX "" SUFFIX ".vst3"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${target}.vst3/Contents/x86_64-win"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${target}.vst3/Contents/x86_64-win")
endfunction()