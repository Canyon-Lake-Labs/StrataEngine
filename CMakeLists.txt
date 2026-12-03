# SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
# Copyright (c) 2026 Canyon Lake Labs
cmake_minimum_required(VERSION 3.20)
project(StrataEngine VERSION 0.3.13 LANGUAGES C CXX)

# Strata Engine - Canyon Lake Labs
# Cross-platform (Windows / Linux) native game engine and editor.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(STRATA_BUILD_TESTS "Build Strata unit tests" ON)
option(STRATA_BUILD_PLAYER "Build standalone Strata player" ON)
option(STRATA_USE_SYSTEM_GLFW "Use system GLFW instead of the bundled copy" OFF)
option(STRATA_WARNINGS_AS_ERRORS "Treat engine warnings as errors" OFF)

set(STRATA_DEPS_DIR "" CACHE PATH "Optional prefix containing OpenGL/X11 development files (local builds)")

if(STRATA_DEPS_DIR)
  list(APPEND CMAKE_PREFIX_PATH "${STRATA_DEPS_DIR}")
  include_directories(SYSTEM "${STRATA_DEPS_DIR}/usr/include")
  link_directories("${STRATA_DEPS_DIR}/usr/lib/x86_64-linux-gnu")
endif()

add_compile_definitions(GL_SILENCE_DEPRECATION)
if(WIN32)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
  if(STRATA_WARNINGS_AS_ERRORS)
    add_compile_options(-Werror)
  endif()
endif()

# ---------------------------------------------------------------------------
# Third party
# ---------------------------------------------------------------------------
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
if(STRATA_USE_SYSTEM_GLFW)
  find_package(glfw3 3.3 REQUIRED)
elseif(NOT EMSCRIPTEN)
  add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
endif()

add_library(strata_imgui STATIC
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp
  third_party/imgui/misc/cpp/imgui_stdlib.cpp
  third_party/imgui/backends/imgui_impl_glfw.cpp
  third_party/imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(strata_imgui PUBLIC
  third_party/imgui
  third_party/imgui/backends
)
if(EMSCRIPTEN)
  target_include_directories(strata_imgui PUBLIC third_party/imgui)
else()
  target_link_libraries(strata_imgui PUBLIC glfw)
endif()
target_compile_definitions(strata_imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)
if(EMSCRIPTEN)
  # WebGL2: GLES3 headers via a small shim instead of the glad loader.
  add_library(strata_glad INTERFACE)
  target_include_directories(strata_glad INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Engine/Platform/web)
  target_compile_definitions(strata_imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
  target_compile_options(strata_imgui PUBLIC -sUSE_GLFW=3)
else()
  add_library(strata_glad STATIC third_party/glad/src/gl.c)
  target_include_directories(strata_glad PUBLIC third_party/glad/include)
endif()

add_library(strata_lua STATIC
  third_party/lua/lapi.c third_party/lua/lauxlib.c third_party/lua/lbaselib.c
  third_party/lua/linit.c third_party/lua/liolib.c
  third_party/lua/lcode.c third_party/lua/lcorolib.c third_party/lua/lctype.c
  third_party/lua/ldblib.c third_party/lua/ldebug.c third_party/lua/ldo.c
  third_party/lua/ldump.c third_party/lua/lfunc.c third_party/lua/lgc.c
  third_party/lua/llex.c third_party/lua/lmathlib.c third_party/lua/lmem.c
  third_party/lua/loadlib.c third_party/lua/lobject.c third_party/lua/lopcodes.c
  third_party/lua/loslib.c third_party/lua/lparser.c third_party/lua/lstate.c
  third_party/lua/lstring.c third_party/lua/lstrlib.c third_party/lua/ltable.c
  third_party/lua/ltablib.c third_party/lua/ltm.c third_party/lua/lundump.c
  third_party/lua/lutf8lib.c third_party/lua/lvm.c third_party/lua/lzio.c
)
target_include_directories(strata_lua PUBLIC third_party/lua)
if(WIN32)
  target_compile_definitions(strata_lua PRIVATE LUA_USE_WINDOWS)
else()
  target_compile_definitions(strata_lua PRIVATE LUA_USE_LINUX)
endif()

# ---------------------------------------------------------------------------
# Engine
# ---------------------------------------------------------------------------
file(GLOB_RECURSE STRATA_ENGINE_SOURCES CONFIGURE_DEPENDS
  Engine/Core/*.cpp
  Engine/Platform/*.cpp
  Engine/Renderer/*.cpp
  Engine/Scene/*.cpp
  Engine/Components/*.cpp
  Engine/Assets/*.cpp
  Engine/Physics/*.cpp
  Engine/AI/*.cpp
  Engine/UI/*.cpp
  Engine/Audio/*.cpp
  Engine/Scripting/*.cpp
  Engine/Runtime/*.cpp
  Engine/Map/*.cpp
  Engine/Editor/*.cpp
  Engine/Animation/*.cpp
)

add_library(strata_engine STATIC ${STRATA_ENGINE_SOURCES})
target_include_directories(strata_engine PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  Engine
)
if(EMSCRIPTEN)
  target_link_libraries(strata_engine PUBLIC strata_imgui strata_glad strata_lua)
else()
  target_link_libraries(strata_engine PUBLIC strata_imgui strata_glad strata_lua glfw)
endif()
target_compile_definitions(strata_engine PUBLIC
  STRATA_VERSION="${PROJECT_VERSION}"
  GLFW_INCLUDE_NONE
)
if(EMSCRIPTEN)
  target_compile_definitions(strata_engine PRIVATE STRATA_PLATFORM_LINUX=1 STRATA_PLATFORM_WEB=1)
elseif(WIN32)
  target_compile_definitions(strata_engine PRIVATE STRATA_PLATFORM_WINDOWS=1)
  target_link_libraries(strata_engine PUBLIC opengl32 ws2_32 winmm shell32 ole32 comdlg32 winhttp)
else()
  target_compile_definitions(strata_engine PRIVATE STRATA_PLATFORM_LINUX=1)
  find_package(Threads REQUIRED)
  find_package(OpenSSL QUIET)
  target_link_libraries(strata_engine PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
  if(OpenSSL_FOUND)
    target_compile_definitions(strata_engine PRIVATE STRATA_HAS_OPENSSL=1)
    target_link_libraries(strata_engine PUBLIC OpenSSL::SSL OpenSSL::Crypto)
  endif()
endif()
if(UNIX AND NOT APPLE)
  # OpenAL is loaded dynamically at runtime; no hard link dependency.
endif()

# ---------------------------------------------------------------------------
# Applications
# ---------------------------------------------------------------------------
add_executable(StrataEditor Engine/App/EditorMain.cpp)
target_link_libraries(StrataEditor PRIVATE strata_engine)
set_target_properties(StrataEditor PROPERTIES OUTPUT_NAME "StrataEditor")

if(EMSCRIPTEN)
  # Web build: the editor only, packaged as index.html + wasm + data.
  target_link_options(StrataEditor PRIVATE
    -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sSTACK_SIZE=2097152
    -sEXIT_RUNTIME=0 -sFORCE_FILESYSTEM=1 -lidbfs.js -fexceptions
    "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/Engine/Platform/web/persist.js"
    "SHELL:--preload-file ${CMAKE_CURRENT_SOURCE_DIR}/Resources@/Resources"
    "SHELL:--preload-file ${CMAKE_CURRENT_SOURCE_DIR}/Templates@/Templates"
    "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/Engine/Platform/web/shell.html")
  target_compile_options(strata_engine PUBLIC -fexceptions -sUSE_GLFW=3)
  set_target_properties(StrataEditor PROPERTIES SUFFIX ".html")
else()
add_executable(StrataHub Engine/App/HubMain.cpp)
target_link_libraries(StrataHub PRIVATE strata_engine)
set_target_properties(StrataHub PROPERTIES OUTPUT_NAME "StrataHub")

if(STRATA_BUILD_PLAYER)
  add_executable(StrataPlayer Engine/App/PlayerMain.cpp)
  target_link_libraries(StrataPlayer PRIVATE strata_engine)
  set_target_properties(StrataPlayer PROPERTIES OUTPUT_NAME "StrataPlayer")

  # "Compile Game" library output: the player as a shared library + a tiny launcher.
  set_target_properties(strata_engine strata_imgui strata_glad strata_lua PROPERTIES POSITION_INDEPENDENT_CODE ON)
  add_library(StrataGame SHARED Engine/App/PlayerMain.cpp)
  target_compile_definitions(StrataGame PRIVATE STRATA_GAME_LIBRARY)
  target_link_libraries(StrataGame PRIVATE strata_engine)
  set_target_properties(StrataGame PROPERTIES OUTPUT_NAME "StrataGame" CXX_VISIBILITY_PRESET default)
  if(WIN32)
    set_target_properties(StrataGame PROPERTIES PREFIX "")
  endif()
  add_executable(StrataLauncher Engine/App/LauncherMain.cpp)
  set_target_properties(StrataLauncher PROPERTIES OUTPUT_NAME "StrataLauncher")
endif()
endif()

# ---------------------------------------------------------------------------
# Windows resources, GUI subsystem, and installer metadata
# ---------------------------------------------------------------------------
if(WIN32)
  enable_language(RC)
  # Keep forward slashes: RC treats backslash escapes in quoted paths on Windows.
  set(STRATA_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Branding/strata.ico")
  set(STRATA_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/StrataIcon.rc")
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Branding/Strata.rc.in"
    "${STRATA_ICON_RC}"
    @ONLY
  )
  target_sources(StrataEditor PRIVATE "${STRATA_ICON_RC}")
  target_sources(StrataHub PRIVATE "${STRATA_ICON_RC}")
  if(STRATA_BUILD_PLAYER)
    target_sources(StrataPlayer PRIVATE "${STRATA_ICON_RC}")
  endif()
  # These are GUI applications. Keep the console window hidden; the editor
  # still accepts CLI flags when launched by a terminal or updater.
  set_target_properties(StrataEditor StrataHub PROPERTIES WIN32_EXECUTABLE TRUE)
  if(STRATA_BUILD_PLAYER)
    set_target_properties(StrataPlayer PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(StrataLauncher PRIVATE "${STRATA_ICON_RC}")
    set_target_properties(StrataLauncher PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
      target_link_options(StrataLauncher PRIVATE /ENTRY:mainCRTStartup)
    endif()
  endif()
  if(MSVC)
    # Keep ordinary main() entry points while linking against the Windows subsystem.
    target_link_options(StrataEditor PRIVATE /ENTRY:mainCRTStartup)
    target_link_options(StrataHub PRIVATE /ENTRY:mainCRTStartup)
    if(STRATA_BUILD_PLAYER)
      target_link_options(StrataPlayer PRIVATE /ENTRY:mainCRTStartup)
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(STRATA_BUILD_TESTS)
  enable_testing()
  add_executable(StrataTests
    Tests/TestMain.cpp
    Tests/MathTests.cpp
    Tests/SceneTests.cpp
    Tests/PrefabTests.cpp
    Tests/PhysicsTests.cpp
    Tests/NavigationTests.cpp
    Tests/AssetTests.cpp
    Tests/GDScriptTests.cpp
    Tests/MapTests.cpp
    Tests/PresentationTests.cpp
    Tests/EffectsTests.cpp
    Tests/CharacterTests.cpp
    Tests/EditorTests.cpp
    Tests/AssetToolsTests.cpp
    Tests/DebugToolsTests.cpp
    Tests/UITests.cpp
  )
  target_link_libraries(StrataTests PRIVATE strata_engine)
  target_include_directories(StrataTests PRIVATE Tests)
  add_test(NAME StrataUnitTests COMMAND StrataTests)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
if(EMSCRIPTEN)
  install(TARGETS StrataEditor RUNTIME DESTINATION .)
else()
install(TARGETS StrataEditor StrataHub RUNTIME DESTINATION .)
endif()
if(STRATA_BUILD_PLAYER AND NOT EMSCRIPTEN)
  install(TARGETS StrataPlayer StrataLauncher RUNTIME DESTINATION .)
  install(TARGETS StrataGame RUNTIME DESTINATION . LIBRARY DESTINATION .)
endif()
install(DIRECTORY Resources DESTINATION . OPTIONAL)
install(DIRECTORY Templates DESTINATION . OPTIONAL)
install(FILES README.md LICENSE LICENSE-NOTICES.md THIRD-PARTY-LICENSES.md NOTICE.md TRADEMARK.md COPYRIGHT.md DESTINATION . OPTIONAL)

# Copy runtime resources next to binaries for development runs.
if(NOT EMSCRIPTEN)
add_custom_command(TARGET StrataEditor POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources" "$<TARGET_FILE_DIR:StrataEditor>/Resources"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/Templates" "$<TARGET_FILE_DIR:StrataEditor>/Templates"
  VERBATIM
)
endif()

# ---------------------------------------------------------------------------
# Windows installer (NSIS via CPack)
# ---------------------------------------------------------------------------
if(WIN32)
  set(CPACK_GENERATOR "NSIS")
  set(CPACK_PACKAGE_NAME "StrataEngine")
  set(CPACK_PACKAGE_VENDOR "Canyon Lake Labs")
  set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
  set(CPACK_PACKAGE_FILE_NAME "StrataEngine-${PROJECT_VERSION}-win64-setup")
  set(CPACK_PACKAGE_INSTALL_DIRECTORY "Strata Engine")
  set(CPACK_NSIS_DISPLAY_NAME "Strata Engine")
  set(CPACK_NSIS_PACKAGE_NAME "Strata Engine")
  set(CPACK_NSIS_INSTALLED_ICON_NAME "StrataHub.exe")
  set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Branding/strata.ico")
  set(CPACK_NSIS_MENU_LINKS
      "StrataHub.exe;Strata Hub"
      "StrataEditor.exe;Strata Editor"
      "StrataPlayer.exe;Strata Player")
  set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
  include(CPack)
endif()
