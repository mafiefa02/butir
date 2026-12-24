cmake_minimum_required(VERSION 3.22.1)

project(butir_scanner_core LANGUAGES CXX)

add_library(butir_scanner_core STATIC src/scanner.cpp)
target_include_directories(butir_scanner_core PUBLIC include)
target_compile_features(butir_scanner_core PUBLIC cxx_std_20)
set_target_properties(
  butir_scanner_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON
)

# The Android build adds this folder as a subdirectory and needs only the library.
if(PROJECT_IS_TOP_LEVEL)
  target_compile_options(butir_scanner_core PRIVATE -Wall -Wextra -Werror)

  enable_testing()
  add_executable(scanner_test tests/scanner_test.cpp)
  target_link_libraries(scanner_test PRIVATE butir_scanner_core)
  target_compile_options(scanner_test PRIVATE -Wall -Wextra -Werror)
  add_test(NAME scanner COMMAND scanner_test)
endif()
