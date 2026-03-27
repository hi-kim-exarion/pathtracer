cmake_minimum_required(VERSION 3.16)
project(pathtracer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_AUTOMOC ON)

# ── Dependencies via FetchContent ──────────────────────────────────────────────
include(FetchContent)

# GLM (header-only math library)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.1
)
FetchContent_MakeAvailable(glm)

# dr_libs (single-header audio I/O)
FetchContent_Declare(
    dr_libs
    GIT_REPOSITORY https://github.com/mackron/dr_libs.git
    GIT_TAG        master
)
FetchContent_MakeAvailable(dr_libs)

# ── pocketfft (header-only, vendored) ─────────────────────────────────────────
add_library(pocketfft INTERFACE)
target_include_directories(pocketfft INTERFACE ${CMAKE_SOURCE_DIR}/external/pocketfft)

# ── dr_wav interface library ──────────────────────────────────────────────────
add_library(dr_wav INTERFACE)
target_include_directories(dr_wav INTERFACE ${dr_libs_SOURCE_DIR})

# miniaudio (single-file audio playback) — only fetch, don't run its CMakeLists
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        master
)
FetchContent_Populate(miniaudio)
add_library(miniaudio_hdr INTERFACE)
target_include_directories(miniaudio_hdr INTERFACE ${miniaudio_SOURCE_DIR})

# ── Core simulation library ──────────────────────────────────────────────────
add_library(pathtracer_core STATIC
    src/core/room.cpp
    src/core/tracer.cpp
    src/core/ir_generator.cpp
)
target_link_libraries(pathtracer_core PUBLIC glm::glm pocketfft dr_wav)
target_include_directories(pathtracer_core PUBLIC ${CMAKE_SOURCE_DIR}/src/core)

# ── CLI executable ───────────────────────────────────────────────────────────
add_executable(pathtracer src/cli/main.cpp)
target_link_libraries(pathtracer PRIVATE pathtracer_core)

# ── Qt6 GUI executable ──────────────────────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
qt_add_executable(pathtracer_gui
    src/gui/main.cpp
    src/gui/MainWindow.cpp
    src/gui/AudioPlayer.cpp
)
target_link_libraries(pathtracer_gui PRIVATE pathtracer_core Qt6::Widgets Qt6::Concurrent miniaudio_hdr)
if(APPLE)
    target_link_libraries(pathtracer_gui PRIVATE
        "-framework CoreAudio" "-framework AudioToolbox" "-framework CoreFoundation")
endif()
