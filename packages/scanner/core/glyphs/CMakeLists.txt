cmake_minimum_required(VERSION 3.22.1)

project(butir_make_glyphs LANGUAGES CXX)

include(FetchContent)

FetchContent_Declare(
  stb_truetype
  URL https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_truetype.h
  URL_HASH SHA256=428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
  DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_Declare(
  dejavu
  URL https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/dejavu-fonts-ttf-2.37.zip
  URL_HASH SHA256=7576310b219e04159d35ff61dd4a4ec4cdba4f35c00e002a136f00e96a908b0a
)
FetchContent_MakeAvailable(stb_truetype dejavu)

add_executable(make_glyphs make_glyphs.cpp)
target_compile_features(make_glyphs PRIVATE cxx_std_20)
target_include_directories(make_glyphs SYSTEM PRIVATE ${stb_truetype_SOURCE_DIR})
target_compile_definitions(make_glyphs PRIVATE DEJAVU_FOLDER="${dejavu_SOURCE_DIR}/ttf")
