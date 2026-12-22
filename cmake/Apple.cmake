if(NOT APPLE OR NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
  message(FATAL_ERROR "The selected build baseline is native macOS arm64")
endif()
if(NOT CMAKE_VERSION VERSION_EQUAL POLYHEDRA_PIN_CMAKE)
  message(FATAL_ERROR "Expected CMake ${POLYHEDRA_PIN_CMAKE}, got ${CMAKE_VERSION}")
endif()
option(POLYHEDRA_HOSTED_CI "Allow the GitHub runner's Apple Clang build" OFF)
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
  message(FATAL_ERROR "Apple Clang required")
endif()
if(NOT POLYHEDRA_HOSTED_CI)
  if(NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^${POLYHEDRA_PIN_APPLECLANG}")
    message(FATAL_ERROR "Expected Apple clang ${POLYHEDRA_PIN_APPLECLANG}")
  endif()
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --version
    OUTPUT_VARIABLE compiler_version OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY)
  if(NOT compiler_version MATCHES "${POLYHEDRA_PIN_COMPILER_BUILD}")
    message(FATAL_ERROR
      "Compiler build does not match the recorded pin "
      "${POLYHEDRA_PIN_COMPILER_BUILD} (re-record pins when the toolchain is "
      "upgraded)")
  endif()
endif()
execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE sdk_path
  OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT sdk_path MATCHES "MacOSX")
  message(FATAL_ERROR "No macOS SDK selected")
endif()
message(STATUS "POLYHEDRA build baseline: ${CMAKE_CXX_COMPILER_ID} "
  "${CMAKE_CXX_COMPILER_VERSION}, SDK ${sdk_path}")
if(NOT CMAKE_GENERATOR STREQUAL "Unix Makefiles")
  message(FATAL_ERROR "The selected generator is Unix Makefiles")
endif()

set(POLYHEDRA_SANITIZER "none" CACHE STRING "none, address-undefined or thread")
set_property(CACHE POLYHEDRA_SANITIZER PROPERTY STRINGS none address-undefined thread)
if(POLYHEDRA_SANITIZER STREQUAL "address-undefined")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
elseif(POLYHEDRA_SANITIZER STREQUAL "thread")
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
  add_link_options(-fsanitize=thread)
elseif(NOT POLYHEDRA_SANITIZER STREQUAL "none")
  message(FATAL_ERROR "Unknown POLYHEDRA_SANITIZER value")
endif()

# Warnings-as-errors is applied per first-party target (see the root
# CMakeLists polyhedra_warnings function); pristine third-party code is
# compiled without it.
add_compile_options(-ffp-contract=off -fno-fast-math)