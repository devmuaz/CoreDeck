set(
    COREDECK_SPARKLE_PUBLIC_KEY "$ENV{COREDECK_SPARKLE_PUBLIC_KEY}"
    CACHE STRING "Public EdDSA key for stable macOS DMG updates"
)
if(
    COREDECK_SPARKLE_PUBLIC_KEY STREQUAL ""
    OR NOT PROJECT_VERSION_FULL STREQUAL PROJECT_VERSION
)
    return()
endif()

string(LENGTH "${COREDECK_SPARKLE_PUBLIC_KEY}" _sparkle_key_length)
if(
    NOT _sparkle_key_length EQUAL 44
    OR NOT COREDECK_SPARKLE_PUBLIC_KEY MATCHES "^[A-Za-z0-9+/]+=$"
)
    message(FATAL_ERROR
        "COREDECK_SPARKLE_PUBLIC_KEY must be Sparkle's "
        "base64-encoded public EdDSA key"
    )
endif()

if(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    set(COREDECK_MAC_UPDATE_ASSET "coredeck-darwin-arm64")
elseif(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
    set(COREDECK_MAC_UPDATE_ASSET "coredeck-darwin-x86-64")
else()
    message(FATAL_ERROR
        "Stable CoreDeck DMG updates require an arm64 or x86_64 macOS build"
    )
endif()

include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(_sparkle_version 2.10.1)
string(CONCAT _sparkle_download_url
    "https://github.com/sparkle-project/Sparkle/releases/download"
    "/${_sparkle_version}/Sparkle-${_sparkle_version}.tar.xz"
)
FetchContent_Declare(sparkle
    URL "${_sparkle_download_url}"
    URL_HASH
        SHA256=1a856d2a9edb8e628de88121d7be04cf0e2167f8641650b78fca00b14244cf27
)
FetchContent_MakeAvailable(sparkle)

set(_sparkle_framework "${sparkle_SOURCE_DIR}/Sparkle.framework")
add_library(coredeck_mac_updater STATIC src/platform/mac_updater.mm)
target_compile_options(coredeck_mac_updater PRIVATE
    -fobjc-arc
    "-F${sparkle_SOURCE_DIR}"
)
target_compile_definitions(coredeck_mac_updater PUBLIC COREDECK_MAC_UPDATER)
target_link_libraries(coredeck_mac_updater PRIVATE
    coredeck_platform
    "${_sparkle_framework}"
    "-framework AppKit"
)
target_link_libraries(coredeck_gui PRIVATE coredeck_mac_updater)

set_target_properties(${PROJECT_NAME} PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in"
    BUILD_WITH_INSTALL_RPATH TRUE
)
set_property(TARGET ${PROJECT_NAME} APPEND
    PROPERTY BUILD_RPATH "@executable_path/../Frameworks"
)
set_property(TARGET ${PROJECT_NAME} APPEND
    PROPERTY INSTALL_RPATH "@executable_path/../Frameworks"
)

set(_sparkle_bundle_dir "$<TARGET_BUNDLE_CONTENT_DIR:${PROJECT_NAME}>")
set(_embedded_sparkle "${_sparkle_bundle_dir}/Frameworks/Sparkle.framework")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${_embedded_sparkle}"
    COMMAND /usr/bin/ditto "${_sparkle_framework}" "${_embedded_sparkle}"
    COMMAND ${CMAKE_COMMAND} -E copy "${sparkle_SOURCE_DIR}/LICENSE"
        "${_sparkle_bundle_dir}/Resources/Sparkle-LICENSE.txt"
    VERBATIM
)
file(WRITE "${CMAKE_BINARY_DIR}/sparkle-tools-path.txt"
    "${sparkle_SOURCE_DIR}/bin\n"
)
