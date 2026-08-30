cmake_minimum_required(VERSION 3.16)
project(zune-deploy-native)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if (NOT MSVC)
    set(CMAKE_CXX_FLAGS "-fdiagnostics-color=always")
endif()

# api.cpp uses std::filesystem
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Options for andriod-file-transfer-linux
set(BUILD_MTPZ       ON  CACHE BOOL "" FORCE)
set(BUILD_FUSE       OFF CACHE BOOL "" FORCE)
set(BUILD_PYTHON     OFF CACHE BOOL "" FORCE)
set(BUILD_TAGLIB     OFF CACHE BOOL "" FORCE)
set(BUILD_QT_UI      OFF CACHE BOOL "" FORCE)

# macOS + Windows: static-link AFTL into the single shared lib so there is
# nothing extra to ship. Linux keeps the upstream shared mtp-ng.
if (APPLE OR WIN32)
    set(BUILD_SHARED_LIB OFF CACHE BOOL "" FORCE)
else()
    set(BUILD_SHARED_LIB ON  CACHE BOOL "" FORCE)
endif()

if (WIN32)
    # The Linux/BSD USB backends need usbfs/IOKit; on Windows we go through libusb
    # (WinUSB / UsbDk under the hood).
    set(USB_BACKEND_LIBUSB ON CACHE BOOL "" FORCE)
endif()

if (APPLE AND NOT OPENSSL_ROOT_DIR)
    # openssl@3 is keg-only under Homebrew; hint find_package to it when available
    find_program(BREW brew)
    if (BREW)
        execute_process(COMMAND ${BREW} --prefix openssl@3 OUTPUT_VARIABLE OPENSSL_ROOT_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif()
endif()

add_subdirectory(vendor/android-file-transfer-linux)

add_library(${PROJECT_NAME} SHARED
    src/api.cpp
)

if (MSVC)
    # libusb.h (pulled in transitively) force-includes <windows.h>
    target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    target_compile_options(${PROJECT_NAME} PRIVATE /EHsc)
endif()

target_include_directories(${PROJECT_NAME} PRIVATE vendor/android-file-transfer-linux/mtp)

if (APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE mtp-ng-static)
    # a static archive doesn't propagate mtp-ng-static's PRIVATE deps; link them here
    find_package(OpenSSL REQUIRED)
    find_library(IOKIT_LIBRARY IOKit)
    find_library(CORE_LIBRARY CoreFoundation)
    target_link_libraries(${PROJECT_NAME} PRIVATE OpenSSL::Crypto ${IOKIT_LIBRARY} ${CORE_LIBRARY})
elseif (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE mtp-ng-static)
    # same story as macOS: re-link the static lib's PRIVATE deps
    find_package(OpenSSL REQUIRED)
    find_package(PkgConfig QUIET)
    set(_zdn_libusb "")
    if (PKG_CONFIG_FOUND)
        pkg_check_modules(LIBUSB IMPORTED_TARGET libusb-1.0)
    endif()
    if (TARGET PkgConfig::LIBUSB)
        set(_zdn_libusb PkgConfig::LIBUSB)
    else()
        find_library(_zdn_libusb NAMES usb-1.0 libusb-1.0 REQUIRED)
    endif()
    target_link_libraries(${PROJECT_NAME} PRIVATE
        OpenSSL::Crypto ${_zdn_libusb}
        setupapi ole32 advapi32 ws2_32 crypt32 user32)
else()
    target_link_libraries(${PROJECT_NAME} PRIVATE mtp-ng)
endif()
