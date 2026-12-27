cmake_minimum_required(VERSION 3.15)

project(ClipThat
    VERSION 2.1.0
    DESCRIPTION "Lightweight clipboard manager for Windows"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(CLAY_INCLUDE_ALL_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    clay
    GIT_REPOSITORY https://github.com/nicbarker/clay.git
    GIT_TAG v0.14
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    qrcodegen
    GIT_REPOSITORY https://github.com/nayuki/QR-Code-generator.git
    GIT_TAG v1.8.0
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(raylib clay qrcodegen)

add_library(qrcodegen STATIC
    ${qrcodegen_SOURCE_DIR}/c/qrcodegen.c
)
target_include_directories(qrcodegen PUBLIC ${qrcodegen_SOURCE_DIR}/c)

# ---------------------------------------------------------------------------
# SQLite3 - bundled amalgamation built as its own static library
# ---------------------------------------------------------------------------
add_library(sqlite3 STATIC
    src/database/sqlite3.c
)

target_include_directories(sqlite3 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/database)

# Unicode CRT / Windows API (replaces CharacterSet=Unicode from the old VS project)
target_compile_definitions(sqlite3 PRIVATE UNICODE _UNICODE)

# ---------------------------------------------------------------------------
# ClipThat executable
# ---------------------------------------------------------------------------
# WIN32 = Windows GUI subsystem with the WinMain entry point, no console window
add_executable(ClipThat WIN32
    src/app/historyWindow.c
    src/app/main.c
    src/app/mainWindow.c
    src/clipboard/clipboard.c
    src/clipboard/history.c
    src/clipboard/paste.c
    src/database/database.c
    src/database/session.c
    src/platform/path.c
    src/platform/settings.c
    src/platform/singleInstanceguard.c
    src/platform/startup.c
    src/platform/trayIcon.c
    src/platform/updater.c
    src/qr/qrCode.c
    src/ui/uiClayImpl.c
    src/ui/uiPlatform.c
    src/ui/uiIcons.c
    src/ui/uiRenderer.c
    src/ui/uiTitleBar.c
    src/ui/uiSearchBar.c
    src/ui/uiFilterTabs.c
    src/ui/uiEntriesList.c
    src/ui/uiFooter.c
    src/ui/uiInput.c
    src/ui/uiQrModal.c
    src/ui/uiApp.c
    src/ui/uiSmokeTest.c
    resources/ClipThat.rc
)

target_include_directories(ClipThat PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include/app
    ${CMAKE_CURRENT_SOURCE_DIR}/include/clipboard
    ${CMAKE_CURRENT_SOURCE_DIR}/include/database
    ${CMAKE_CURRENT_SOURCE_DIR}/include/platform
    ${CMAKE_CURRENT_SOURCE_DIR}/include/qr
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ui
    ${clay_SOURCE_DIR}
)

if(MSVC)
    target_compile_options(ClipThat PRIVATE /sdl)
    set_source_files_properties(src/ui/uiClayImpl.c PROPERTIES COMPILE_OPTIONS "/sdl-")
endif()

target_compile_definitions(ClipThat PRIVATE
    UNICODE
    _UNICODE
    CLIPTHAT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    CLIPTHAT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    CLIPTHAT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    CLIPTHAT_VERSION_STR="${PROJECT_VERSION}"
)

target_link_libraries(ClipThat PRIVATE
    sqlite3   # bundled static library built from src/sqlite3.c
    qrcodegen
    raylib
    opengl32
    gdi32
    winmm
    dwmapi
    winhttp
    kernel32
    user32    # windows, clipboard, hotkeys, simulated input
    comctl32
    advapi32  # registry API (startup registration)
    shell32   # tray icon, SHGetKnownFolderPath
    ole32     # CoTaskMemFree
)
