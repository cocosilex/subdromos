cmake_minimum_required(VERSION 3.25.1)

project(subdromos LANGUAGES CXX C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

find_package(Threads REQUIRED)
find_package(SDL3 REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenGL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Fontconfig REQUIRED)

include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        b8287e786bd5003f5c9f6e41949a2bf9f66ed819 # docking branch, 1.93.2 WIP
)
FetchContent_MakeAvailable(imgui)

include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03 # v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

include(FetchContent)
FetchContent_Declare(
    miniaudio_source
    # Version 0.11.26
    URL https://raw.githubusercontent.com/mackron/miniaudio/877ea4a7c2601c7b0f2a44e83dfac42e6470fea6/miniaudio.h
    URL_HASH SHA256=6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(miniaudio_source)

FetchContent_Declare(
    stb_image_source
    URL https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image.h
    URL_HASH SHA256=dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(stb_image_source)

file(GENERATE
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/stb_image_impl.c"
    CONTENT "#define STB_IMAGE_IMPLEMENTATION\n#define STBI_NO_STDIO\n#define STBI_MAX_DIMENSIONS 4096\n#include \"stb_image.h\"\n"
)

add_library(stb_image STATIC
    "${CMAKE_CURRENT_BINARY_DIR}/stb_image_impl.c"
)

target_include_directories(stb_image SYSTEM PUBLIC
    ${stb_image_source_SOURCE_DIR}
)

target_link_libraries(stb_image PRIVATE m)

add_library(miniaudio STATIC
    "${CMAKE_CURRENT_BINARY_DIR}/miniaudio_impl.c"
)

file(GENERATE 
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/miniaudio_impl.c"
    CONTENT "#define MINIAUDIO_IMPLEMENTATION\n#include \"miniaudio.h\"\n"
)

target_include_directories(miniaudio PUBLIC
    ${miniaudio_source_SOURCE_DIR}
)

target_link_libraries(miniaudio PUBLIC
    Threads::Threads
    ${CMAKE_DL_LIBS}
    m
)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)

target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
)

# Enables characters above U+FFFF, such as rare Chinese ideographs.
target_compile_definitions(imgui PUBLIC IMGUI_USE_WCHAR32)

add_executable(binary_to_compressed_c
    ${imgui_SOURCE_DIR}/misc/fonts/binary_to_compressed_c.cpp
)

# Compresses a font into build/generated/<name>.hpp, which defines font_<name>_compressed_data.
function(embed_font name source)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/generated/${name}.hpp")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND /bin/sh -c "\"$1\" -nostatic \"$2\" \"font_$3\" > \"$4\"" -- "$<TARGET_FILE:binary_to_compressed_c>" "${source}" "${name}" "${output}"
        DEPENDS binary_to_compressed_c "${source}"
        VERBATIM
    )
endfunction()

embed_font(plus_jakarta_sans "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/PlusJakartaSans-Regular.ttf")
embed_font(plus_jakarta_sans_bold "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/PlusJakartaSans-Bold.ttf")
embed_font(lucide "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/lucide-subset.ttf")

# Embeds the application icon into build/generated/app_icon_<size>.hpp, which defines app_icon_<size>_png.
foreach(size 64 256)
    set(png "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/subdromos-icon-${size}.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${png}")
    file(READ "${png}" bytes HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
    file(CONFIGURE
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/app_icon_${size}.hpp"
        CONTENT "inline constexpr unsigned char app_icon_${size}_png[] = {@bytes@};\n"
        @ONLY
    )
endforeach()

add_executable(${PROJECT_NAME}
    src/main.cpp
    
    src/core/state.cpp
    src/core/page_history.cpp
    src/core/threadpool.cpp
    src/core/library/collation.cpp
    src/core/library/lists.cpp
    src/core/library/pages.cpp
    src/core/library/parsing.cpp
    src/core/library/playback.cpp
    src/core/storage/cover_store.cpp
    src/core/storage/credentials.cpp
    src/core/storage/disk_cache.cpp
    src/core/storage/files.cpp
    src/core/storage/settings.cpp
    
    src/audio/player.cpp
    src/audio/track_stream.cpp
    
    src/net/subsonic_client.cpp
    src/net/md5.cpp
    src/net/requests.cpp
    src/net/subsonic_session.cpp
    
    src/ui/window.cpp
    src/ui/shortcuts.cpp
    src/ui/navigation.cpp
    src/ui/style/theme.cpp
    src/ui/rendering/image_cache.cpp
    src/ui/rendering/blur.cpp
    src/ui/rendering/glass.cpp
    src/ui/rendering/animation.cpp
    src/ui/rendering/redraw.cpp
    src/ui/rendering/canvas.cpp
    src/ui/rendering/frame_diff.cpp
    src/ui/style/app_icon.cpp
    src/ui/style/fallback_fonts.cpp
    src/ui/components/sidebar.cpp
    src/ui/components/history_buttons.cpp
    src/ui/components/player.cpp
    src/ui/components/queue.cpp
    src/ui/components/lyrics.cpp
    src/ui/components/widgets.cpp
    src/ui/components/library_widgets.cpp
    src/ui/views/login_view.cpp
    src/ui/views/albums_view.cpp
    src/ui/views/artists_view.cpp
    src/ui/views/songs_view.cpp
    src/ui/views/playlists_view.cpp
    src/ui/views/settings/settings_view.cpp
    src/ui/views/settings/settings_widgets.cpp
    src/ui/views/settings/appearance.cpp
    src/ui/views/settings/system.cpp
    src/ui/views/settings/shortcuts.cpp
    src/ui/views/settings/about.cpp
)

target_sources(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated/plus_jakarta_sans.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/plus_jakarta_sans_bold.hpp"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/lucide.hpp"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    src
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    miniaudio
    stb_image
    imgui
    OpenSSL::Crypto
    SDL3::SDL3
    OpenGL::GL
    Threads::Threads
    CURL::libcurl
    Fontconfig::Fontconfig
    nlohmann_json::nlohmann_json
)

# Unit tests, run with: ctest --test-dir build --output-on-failure
option(SUBDROMOS_TESTS "Build the unit tests" ON)
if(SUBDROMOS_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# API documentation, generated in build/docs. Only available if Doxygen is installed.
find_package(Doxygen)
if(DOXYGEN_FOUND)
    add_custom_target(docs
        COMMAND ${CMAKE_COMMAND} -E make_directory build/docs
        COMMAND Doxygen::doxygen Doxyfile
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Generating documentation"
        VERBATIM
    )
endif()

# Formats the sources in place with the style of .clang-format. Only available if clang-format is installed.
find_program(CLANG_FORMAT clang-format)
if(CLANG_FORMAT)
    file(GLOB_RECURSE format_sources CONFIGURE_DEPENDS src/*.cpp src/*.hpp tests/*.cpp tests/*.hpp)
    add_custom_target(format
        COMMAND "${CLANG_FORMAT}" -i ${format_sources}
        COMMENT "Formatting sources"
        VERBATIM
    )
endif()
