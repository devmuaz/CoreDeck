configure_file(build_info.h.in ${CMAKE_BINARY_DIR}/generated/platform/build_info.h @ONLY)

add_library(coredeck_platform STATIC
    archive.cpp
    desktop.cpp
    files.cpp
    http_download.cpp
    i18n.cpp
    log_buffer.cpp
    log_filter.cpp
    paths.cpp
    png.cpp
    process.cpp
    process_stats.cpp
    secrets.cpp
    sha256.cpp
    strings.cpp
)

target_include_directories(coredeck_platform PUBLIC
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}/generated
)
target_precompile_headers(coredeck_platform PRIVATE ${CMAKE_SOURCE_DIR}/src/pch.h)
target_link_libraries(coredeck_platform PUBLIC miniz)

if(WIN32)
    target_sources(coredeck_platform PRIVATE system_tray_windows.cpp)
    target_compile_definitions(coredeck_platform PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(coredeck_platform PUBLIC shell32 ole32 winhttp ws2_32)
    target_link_libraries(coredeck_platform PRIVATE user32)
elseif(APPLE)
    target_sources(coredeck_platform PRIVATE system_tray_mac.mm)
    set_source_files_properties(system_tray_mac.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(coredeck_platform PUBLIC CURL::libcurl "-framework CoreFoundation")
    target_link_libraries(coredeck_platform PRIVATE "-framework AppKit")
elseif(UNIX)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
    target_sources(coredeck_platform PRIVATE system_tray_linux.cpp)
    target_link_libraries(coredeck_platform PUBLIC ${CMAKE_DL_LIBS} Threads::Threads CURL::libcurl)
    target_link_libraries(coredeck_platform PRIVATE PkgConfig::GIO)
else()
    target_link_libraries(coredeck_platform PUBLIC CURL::libcurl)
endif()
target_link_libraries(coredeck_platform PUBLIC Intl::Intl)
