cmake_minimum_required(VERSION 3.23)

include(cmake/Version.cmake)
include(cmake/App.cmake)

project(${APP_NAME} VERSION ${PROJECT_VERSION})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64")
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0")
endif()

if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    if(MSVC)
        add_compile_options(/utf-8)
        add_compile_options($<$<CONFIG:Debug>:/Zi>)
    endif()
endif()

include(cmake/Dependencies.cmake)
include(cmake/CmdlineTools.cmake)

find_package(Threads REQUIRED)

if(NOT WIN32)
    find_package(CURL REQUIRED)
endif()

if(APPLE)
    foreach(_gettext_prefix /opt/homebrew/opt/gettext /usr/local/opt/gettext)
        if(EXISTS "${_gettext_prefix}")
            list(APPEND CMAKE_PREFIX_PATH "${_gettext_prefix}")
        endif()
    endforeach()
endif()
find_package(Intl REQUIRED)
set(_coredeck_msgfmt_hints
    /opt/homebrew/bin
    /opt/homebrew/opt/gettext/bin
    /usr/local/bin
    /usr/local/opt/gettext/bin
)
if(DEFINED ENV{COREDECK_GETTEXT_TOOLS})
    list(APPEND _coredeck_msgfmt_hints "$ENV{COREDECK_GETTEXT_TOOLS}")
endif()
if(DEFINED ENV{VCPKG_INSTALLATION_ROOT})
    list(APPEND _coredeck_msgfmt_hints
        "$ENV{VCPKG_INSTALLATION_ROOT}/installed/x64-windows/tools/gettext/bin"
    )
endif()
foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
    list(APPEND _coredeck_msgfmt_hints
        "${_prefix}/tools/gettext/bin" "${_prefix}/bin"
    )
endforeach()
find_program(
    GETTEXT_MSGFMT_EXECUTABLE msgfmt HINTS ${_coredeck_msgfmt_hints} REQUIRED
)

add_subdirectory(src/platform)
add_subdirectory(src/app)
add_subdirectory(src/core)
add_subdirectory(src/gui)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE coredeck_gui)

include(cmake/Locales.cmake)
include(cmake/Runtime.cmake)
include(cmake/Packaging.cmake)

if(APPLE)
    include(cmake/MacUpdater.cmake)
endif()

option(COREDECK_BUILD_TESTS "Build CoreDeck unit tests" OFF)
if(COREDECK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
