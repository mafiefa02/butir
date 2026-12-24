cmake_minimum_required(VERSION 3.22.1)

project(butir_scanner_core LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(
  butir_scanner_core
  STATIC
  src/alignment.cpp
  src/blocks.cpp
  src/choices.cpp
  src/columns.cpp
  src/components.cpp
  src/fields.cpp
  src/form.cpp
  src/geometry.cpp
  src/glyphs.cpp
  src/grids.cpp
  src/image.cpp
  src/lattice.cpp
  src/layout.cpp
  src/leftovers.cpp
  src/letters.cpp
  src/numbering.cpp
  src/page.cpp
  src/pen.cpp
  src/reading.cpp
  src/rows.cpp
  src/scanner.cpp
  src/sections.cpp
)
target_include_directories(butir_scanner_core PUBLIC include)
target_compile_features(butir_scanner_core PUBLIC cxx_std_20)
set_target_properties(
  butir_scanner_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON
)

# The tools and tests run on a computer only. The phone builds never reach them.
if(PROJECT_IS_TOP_LEVEL)
  target_compile_options(butir_scanner_core PRIVATE -Wall -Wextra -Werror)
  enable_testing()
  add_subdirectory(tools)
  add_subdirectory(tests)
endif()
