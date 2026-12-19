cmake_minimum_required(VERSION 3.20)
project(CastleSiege CXX)
# Windows has two builds: the native one (Win32 + D3D11 + FMOD, needs the FMOD SDK installed) and
# a portable one (SDL2 + OpenGL + the procedural synth audio, no external SDK). The portable build
# is what CI ships, because FMOD needs a licensed SDK download that a build machine does not have.
option(CS_SDL_WINDOWS "Windows: build with SDL2 + OpenGL + synth audio instead of D3D11 + FMOD" OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(COMMON_SRC
    src/engine/Application.cpp
    src/engine/Save.cpp
    src/game/TitleScene.cpp
    src/game/LoadingScene.cpp
    src/game/HomeScene.cpp
    src/game/ArmyScene.cpp
    src/game/BuildScene.cpp
    src/game/ShopScene.cpp
    src/game/ResearchScene.cpp
    src/game/CampaignScene.cpp
    src/game/UpgradeScene.cpp
    src/game/HeroSelectScene.cpp
    src/game/BattleLogScene.cpp
    src/game/VillageScene.cpp
    src/game/SettingsScene.cpp
    src/game/Raid.cpp
    src/game/Objectives.cpp
    src/game/ObjectivesScene.cpp
    src/game/DefenceBattle.cpp)

if(ANDROID)
    # ---------------- Android: SDL2 (fetched at configure time) + GLES 3 + procedural audio ----------------
    # Build with the Android Gradle project in android/, which points CMake at this file and sets
    # ANDROID_ABI / the NDK toolchain. SDL2 is not vendored: FetchContent pulls the pinned release.
    include(FetchContent)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.30.9)
    FetchContent_MakeAvailable(SDL2)

    add_library(CastleSiege SHARED ${COMMON_SRC}
        src/platform/main_sdl.cpp
        src/engine/RenderDevice_GL.cpp
        src/engine/Audio_Synth.cpp)
    # NOMINMAX: <windows.h> (pulled in by SDL) defines min/max as macros, which breaks std::min.
    target_compile_definitions(CastleSiege PRIVATE CS_USE_GL CS_SYNTH_AUDIO NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(CastleSiege PRIVATE src/engine third_party third_party/stb)
    target_link_libraries(CastleSiege PRIVATE SDL2::SDL2 GLESv3 log android)
    # SDLActivity loads "libmain.so" for the game and "libSDL2.so" for SDL.
    set_target_properties(CastleSiege PROPERTIES OUTPUT_NAME "main")
elseif(APPLE)
    # ---------------- macOS: SDL2 + OpenGL + AVFoundation music ----------------
    enable_language(OBJCXX)
    find_package(SDL2 REQUIRED)
    add_executable(CastleSiege ${COMMON_SRC}
        src/platform/main_sdl.cpp
        src/engine/RenderDevice_GL.cpp
        src/engine/Audio_Mac.mm)
    set_source_files_properties(src/engine/Audio_Mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_compile_definitions(CastleSiege PRIVATE CS_USE_GL CS_MAC_AUDIO)
    target_include_directories(CastleSiege PRIVATE src/engine third_party/stb ${SDL2_INCLUDE_DIRS})
    target_link_libraries(CastleSiege PRIVATE ${SDL2_LIBRARIES} "-framework OpenGL" "-framework AVFoundation" "-framework Foundation")
elseif(UNIX)
    # ---------------- Linux dev build: SDL2 + OpenGL (runtime-loaded) + silent audio ----------------
    find_package(SDL2 QUIET)
    if(NOT SDL2_FOUND)
        set(SDL2_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/third_party/sdl2inc;${CMAKE_SOURCE_DIR}/third_party/sdl2inc/SDL2" CACHE STRING "")
        set(SDL2_LIBRARIES "/usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0" CACHE STRING "")
    endif()
    add_executable(CastleSiege ${COMMON_SRC}
        src/platform/main_sdl.cpp
        src/engine/RenderDevice_GL.cpp
        src/engine/Audio_Synth.cpp)
    # NOMINMAX: <windows.h> (pulled in by SDL) defines min/max as macros, which breaks std::min.
    target_compile_definitions(CastleSiege PRIVATE CS_USE_GL CS_SYNTH_AUDIO NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(CastleSiege PRIVATE src/engine third_party third_party/stb ${SDL2_INCLUDE_DIRS})
    target_link_libraries(CastleSiege PRIVATE ${SDL2_LIBRARIES} dl)
elseif(WIN32 AND CS_SDL_WINDOWS)
    # ---------------- Windows (portable): SDL2 (static) + OpenGL + procedural audio ----------------
    # Same sources as the Linux/macOS builds, so the shipped Windows binary and the one this repo
    # is developed against run the same code. SDL2 is built static, so the zip is the exe + assets.
    # Static C runtime (/MT): the zip then needs nothing installed on the machine - no Visual C++
    # redistributable, no SDL2.dll. One exe, one assets folder.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.30.9)
    FetchContent_MakeAvailable(SDL2)

    add_executable(CastleSiege ${COMMON_SRC}
        src/platform/main_sdl.cpp
        src/engine/RenderDevice_GL.cpp
        src/engine/Audio_Synth.cpp)
    # NOMINMAX: <windows.h> (pulled in by SDL) defines min/max as macros, which breaks std::min.
    target_compile_definitions(CastleSiege PRIVATE CS_USE_GL CS_SYNTH_AUDIO NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(CastleSiege PRIVATE src/engine third_party third_party/stb)
    # SDL2main supplies WinMain and calls the SDL entry point, so the game starts with no console window.
    target_link_libraries(CastleSiege PRIVATE SDL2::SDL2main SDL2::SDL2-static)
    set_target_properties(CastleSiege PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(WIN32)
    # ---------------- Windows (native): D3D11 + FMOD ----------------
    set(FMOD_ROOT "C:/Program Files (x86)/FMOD SoundSystem/FMOD Studio API Windows/api" CACHE PATH "")
    add_executable(CastleSiege WIN32 ${COMMON_SRC}
        src/platform/main_win32.cpp
        src/engine/RenderDevice_D3D11.cpp
        src/engine/Audio_FMOD.cpp)
    target_include_directories(CastleSiege PRIVATE
        src/engine third_party/stb
        "${FMOD_ROOT}/core/inc" "${FMOD_ROOT}/studio/inc")
    target_link_directories(CastleSiege PRIVATE
        "${FMOD_ROOT}/core/lib/x64" "${FMOD_ROOT}/studio/lib/x64")
    target_link_libraries(CastleSiege PRIVATE fmodstudio_vc fmod_vc)
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

# Run from the project root so "assets/" resolves. Assets are optional (placeholders render if missing).
