cmake_minimum_required(VERSION 3.16)
project(DGRCheats VERSION 2.0.0 LANGUAGES CXX RC)

if(NOT WIN32)
  message(FATAL_ERROR "Windows only. From Linux use -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # un solo .exe, nessuna DLL
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 _CRT_SECURE_NO_WARNINGS)
if(MSVC)
  add_compile_options(/W4 /utf-8 /EHsc)
else()
  add_compile_options(-Wall -Wextra -Wno-missing-field-initializers -Wno-cast-function-type)
  add_link_options(-static -s)
endif()

add_library(dgr STATIC
  src/core/process.cpp src/core/profile.cpp src/core/reflection.cpp src/core/gamethread.cpp
  src/game/game.cpp src/game/engine.cpp src/game/catalog.cpp src/game/catalog_more.cpp)
target_link_libraries(dgr PUBLIC psapi version user32)

add_executable(DGR-Cheats WIN32 src/ui/main.cpp src/ui/canvas.cpp src/ui/app.cpp src/ui/app.rc)
target_link_libraries(DGR-Cheats dgr d2d1 dwrite dwmapi gdi32)
if(MINGW)
  target_link_options(DGR-Cheats PRIVATE -municode)
elseif(MSVC)
  target_link_options(DGR-Cheats PRIVATE /MANIFEST:NO)  # il manifest e' gia' in app.rc
endif()

add_executable(dgr-cli src/cli.cpp)
target_link_libraries(dgr-cli dgr)

option(DGR_TESTS "Build the fake game used by the tests" OFF)
if(DGR_TESTS)
  add_executable(fakegame tests/fakegame.cpp)
  set_target_properties(fakegame PROPERTIES OUTPUT_NAME "PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping")
  target_link_libraries(fakegame user32 gdi32)
  add_executable(e2e tests/e2e.cpp)
  target_link_libraries(e2e dgr)
endif()
