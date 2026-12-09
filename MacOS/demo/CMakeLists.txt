cmake_minimum_required(VERSION 3.15)

# Universal by default: a CMake running under Rosetta would otherwise produce an
# x86_64-only app. Override with -DCMAKE_OSX_ARCHITECTURES=<arch>.
if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures" FORCE)
endif()

project(TCloudEffectDemoMac LANGUAGES CXX OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# Prebuilt integration: the demo carries its own SDK copy under sdk/tcloud_effect
# (include/ + lib/libtcloud_effect.a), so the demo folder can be distributed on its own.
# Point TCE_ROOT at another SDK root (e.g. the package root ../) when needed.
set(TCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/sdk/tcloud_effect" CACHE PATH
    "TCloudEffect SDK root (must contain include/ and lib/libtcloud_effect.a)")

set(TCE_STATIC_LIB "${TCE_ROOT}/lib/libtcloud_effect.a")
set(TCE_INCLUDE_DIR "${TCE_ROOT}/include")
if(NOT EXISTS "${TCE_STATIC_LIB}")
    message(FATAL_ERROR
        "TCloudEffect static library not found: ${TCE_STATIC_LIB}\n"
        "Pass -DTCE_ROOT=<SDK dir containing include/ and lib/>.")
endif()
if(NOT EXISTS "${TCE_INCLUDE_DIR}/tcloud_effect.hpp")
    message(FATAL_ERROR
        "TCloudEffect headers not found: ${TCE_INCLUDE_DIR}/tcloud_effect.hpp\n"
        "Pass -DTCE_ROOT=<SDK dir containing include/ and lib/>.")
endif()

# The C++ interface ships only as a static library; TCE_STATIC keeps the C header
# consistent with the source build (it is a no-op for tcloud_effect.hpp on macOS).
add_library(tcloud_effect_static STATIC IMPORTED)
set_target_properties(tcloud_effect_static PROPERTIES
    IMPORTED_LOCATION "${TCE_STATIC_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${TCE_INCLUDE_DIR}"
    INTERFACE_COMPILE_DEFINITIONS TCE_STATIC)

set(TRTC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/sdk/trtc/TXLiteAVSDK_TRTC_Mac")
set(TRTC_SLICE "${TRTC_ROOT}/TXLiteAVSDK_TRTC_Mac.xcframework/macos-arm64_x86_64")
set(TXFFMPEG_SLICE "${TRTC_ROOT}/TXFFmpeg.xcframework/macos-arm64_x86_64")
set(TXSOUNDTOUCH_SLICE "${TRTC_ROOT}/TXSoundTouch.xcframework/macos-arm64_x86_64")
if(NOT EXISTS "${TRTC_SLICE}/TXLiteAVSDK_TRTC_Mac.framework")
    message(FATAL_ERROR
        "macOS TRTC SDK not found at ${TRTC_SLICE}.\n"
        "Run scripts/fetch-trtc.sh (or scripts/build.sh, which fetches it automatically).")
endif()

# The TRTC framework may be laid out as Versions/A only (no top-level Headers symlink,
# e.g. after copying the SDK without preserving links). Build a stable include root so
# `#import <TXLiteAVSDK_TRTC_Mac/TRTCCloud.h>` resolves either way.
set(TRTC_INCLUDE_ROOT "${CMAKE_BINARY_DIR}/trtc_include")
file(MAKE_DIRECTORY "${TRTC_INCLUDE_ROOT}")
if(NOT EXISTS "${TRTC_INCLUDE_ROOT}/TXLiteAVSDK_TRTC_Mac")
    file(REMOVE "${TRTC_INCLUDE_ROOT}/TXLiteAVSDK_TRTC_Mac")  # stale link to a moved SDK
    file(CREATE_LINK
        "${TRTC_SLICE}/TXLiteAVSDK_TRTC_Mac.framework/Versions/A/Headers"
        "${TRTC_INCLUDE_ROOT}/TXLiteAVSDK_TRTC_Mac" SYMBOLIC)
endif()

set(DEMO_SOURCES
    src/main.mm
    src/AppDelegate.mm
    src/MainViewController.mm
    src/DemoConfig.cpp
    src/EffectUserId.cpp
    src/UserSigClient.mm
    src/EffectController.mm
    src/TrtcManager.mm
    # Shared demo sources (also used by the Windows demo; pure C++).
    common/UserSigSigner.cpp
    common/SceneCatalog.cpp
)

add_executable(TCloudEffectDemo MACOSX_BUNDLE ${DEMO_SOURCES})

set_source_files_properties(
    src/main.mm
    src/AppDelegate.mm
    src/MainViewController.mm
    src/UserSigClient.mm
    src/EffectController.mm
    src/TrtcManager.mm
    PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

target_include_directories(TCloudEffectDemo PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/common"
    "${TRTC_INCLUDE_ROOT}")

target_link_libraries(TCloudEffectDemo PRIVATE
    tcloud_effect_static
    "-framework Cocoa"
    "${TRTC_SLICE}/TXLiteAVSDK_TRTC_Mac.framework/Versions/A/TXLiteAVSDK_TRTC_Mac"
    "${TXFFMPEG_SLICE}/TXFFmpeg.framework/Versions/A/TXFFmpeg"
    "${TXSOUNDTOUCH_SLICE}/TXSoundTouch.framework/Versions/A/TXSoundTouch")

set_target_properties(TCloudEffectDemo PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/Info.plist"
    BUILD_RPATH "@executable_path/../Frameworks"
    INSTALL_RPATH "@executable_path/../Frameworks")

# Ship the editable config inside the bundle; users can also pass a path by hand.
set_source_files_properties(resources/demo.ini PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(TCloudEffectDemo PRIVATE resources/demo.ini)

# Copy + ad-hoc sign the TRTC frameworks. `ditto` keeps the versioned bundle layout.
# Runs on every build (not just after a relink) so an existing bundle whose frameworks
# were copied without their symlinks is repaired instead of silently staying broken.
set(DEMO_CONTENT "$<TARGET_BUNDLE_CONTENT_DIR:TCloudEffectDemo>")
add_custom_target(TCloudEffectDemoBundle ALL
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bundle-frameworks.sh"
            "${DEMO_CONTENT}" "${TRTC_ROOT}"
    COMMENT "Bundling TRTC frameworks"
    VERBATIM)
add_dependencies(TCloudEffectDemoBundle TCloudEffectDemo)
