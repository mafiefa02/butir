cmake_minimum_required(VERSION 3.22.1)

project(ButirScanner LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(../core core)

add_library(
  ButirScanner SHARED
  src/main/cpp/cpp-adapter.cpp
  ../cpp/HybridScanner.cpp
  ../cpp/photo_file.cpp
)

include(${CMAKE_SOURCE_DIR}/../nitrogen/generated/android/ButirScanner+autolinking.cmake)

target_include_directories(ButirScanner PRIVATE ../cpp)
target_include_directories(ButirScanner SYSTEM PRIVATE ../vendor)
target_link_libraries(ButirScanner butir_scanner_core)

# Google Play requires libraries that load on phones with 16 KB memory pages.
target_link_options(
  ButirScanner PRIVATE "-Wl,-z,common-page-size=16384" "-Wl,-z,max-page-size=16384"
)
