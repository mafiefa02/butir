include(FetchContent)

# Image files and fonts are only for the tools. Each download is pinned by its hash.
set(STB https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7)
set(GOOGLE_FONTS https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl)

function(butir_download name url sha256)
  FetchContent_Declare(
    ${name}
    URL ${url}
    URL_HASH SHA256=${sha256}
    DOWNLOAD_NO_EXTRACT TRUE
  )
endfunction()

butir_download(
  stb_image_write ${STB}/stb_image_write.h
  5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b
)
butir_download(
  stb_truetype ${STB}/stb_truetype.h
  428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
)
butir_download(
  carlito ${GOOGLE_FONTS}/carlito/Carlito-Regular.ttf
  f6418f708baede9789daef5d458c0f53d2a888af9820e8062934e504fedc6595
)
butir_download(
  patrick_hand ${GOOGLE_FONTS}/patrickhand/PatrickHand-Regular.ttf
  0f173b3e6cb6d1af25babf7f0057c5ac4ee11f9992b0469bb817e967ef4ad0fc
)
FetchContent_Declare(
  liberation
  URL https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz
  URL_HASH SHA256=7191c669bf38899f73a2094ed00f7b800553364f90e2637010a69c0e268f25d0
)
FetchContent_MakeAvailable(stb_image_write stb_truetype carlito patrick_hand liberation)

find_package(Threads REQUIRED)

add_library(
  butir_scanner_tools STATIC
  answer_page.cpp
  canvas.cpp
  draw_layout.cpp
  image.cpp
  image_file.cpp
  layout_file.cpp
  marks.cpp
  other_page.cpp
  page_writer.cpp
  photo.cpp
  report.cpp
  score.cpp
  sheet.cpp
  stb.cpp
  ../../cpp/photo_file.cpp
)
target_include_directories(butir_scanner_tools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ../../cpp)
target_include_directories(butir_scanner_tools SYSTEM PRIVATE ../../vendor)
target_link_libraries(butir_scanner_tools PUBLIC butir_scanner_core Threads::Threads)
target_compile_options(
  butir_scanner_tools
  PRIVATE -Wall -Wextra -Werror
  # Compilers join a multiply and an add in different ways, which would change the sheets.
  PUBLIC -ffp-contract=off
)

set_source_files_properties(
  stb.cpp
  PROPERTIES
  COMPILE_OPTIONS "-w"
  INCLUDE_DIRECTORIES
  "${stb_image_write_SOURCE_DIR};${stb_truetype_SOURCE_DIR}"
)
set_source_files_properties(
  canvas.cpp
  PROPERTIES
  COMPILE_DEFINITIONS
  "BUTIR_LIBERATION_FOLDER=\"${liberation_SOURCE_DIR}\";BUTIR_CARLITO_FOLDER=\"${carlito_SOURCE_DIR}\";BUTIR_PATRICK_HAND_FOLDER=\"${patrick_hand_SOURCE_DIR}\""
)

foreach(program generate_sheets generate_sheet_sets photograph score_layouts score_readings detect_layout draw_layout)
  add_executable(${program} ${program}_main.cpp)
  target_link_libraries(${program} PRIVATE butir_scanner_tools)
  target_compile_options(${program} PRIVATE -Wall -Wextra -Werror)
endforeach()
