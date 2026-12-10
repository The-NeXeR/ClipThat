cmake_minimum_required(VERSION 3.15)

project(ClipThat
    VERSION 2.0.0
    DESCRIPTION "Lightweight clipboard manager for Windows"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Third-party UI dependencies: Raylib 5.5 + Clay v0.14
# ---------------------------------------------------------------------------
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

FetchContent_MakeAvailable(raylib clay)

# ---------------------------------------------------------------------------
# SQLite3 - bundled amalgamation built as its own static library
# ---------------------------------------------------------------------------
add_library(sqlite3 STATIC
    src/sqlite3.c
)

target_include_directories(sqlite3 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Unicode CRT / Windows API (replaces CharacterSet=Unicode from the old VS project)
target_compile_definitions(sqlite3 PRIVATE UNICODE _UNICODE)

# ---------------------------------------------------------------------------
# ClipThat executable
# ---------------------------------------------------------------------------
# WIN32 = Windows GUI subsystem with the WinMain entry point, no console window
add_executable(ClipThat WIN32
    src/clipboard.c
    src/database.c
    src/history.c
    src/historyWindow.c
    src/main.c
    src/mainWindow.c
    src/paste.c
    src/path.c
    src/session.c
    src/settings.c
    src/singleInstanceguard.c
    src/startup.c
    src/trayIcon.c
    src/updater.c
    src/Ui/uiClayImpl.c
    src/Ui/uiPlatform.c
    src/Ui/uiIcons.c
    src/Ui/uiRenderer.c
    src/Ui/uiTitleBar.c
    src/Ui/uiSearchBar.c
    src/Ui/uiFilterTabs.c
    src/Ui/uiEntriesList.c
    src/Ui/uiFooter.c
    src/Ui/uiInput.c
    src/Ui/uiApp.c
    src/Ui/uiSmokeTest.c
    resources/ClipThat.rc
)

target_include_directories(ClipThat PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Ui
    ${clay_SOURCE_DIR}
)

if(MSVC)
    # Additional security checks on ClipThat code (without breaking third-party deps)
    target_compile_options(ClipThat PRIVATE /sdl)
    set_source_files_properties(src/Ui/uiClayImpl.c PROPERTIES COMPILE_OPTIONS "/sdl-")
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
    raylib
    opengl32
    gdi32
    winmm
    dwmapi
    winhttp   # auto-update HTTPS queries and downloads
    kernel32
    user32    # windows, clipboard, hotkeys, simulated input
    comctl32  # SetWindowSubclass (window close guard & subclassing)
    advapi32  # registry API (startup registration)
    shell32   # tray icon, SHGetKnownFolderPath
    ole32     # CoTaskMemFree
)
