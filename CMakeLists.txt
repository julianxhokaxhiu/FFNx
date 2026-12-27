#*****************************************************************************#
#    Copyright (C) 2009 Aali132                                               #
#    Copyright (C) 2018 quantumpencil                                         #
#    Copyright (C) 2018 Maxime Bacoux                                         #
#    Copyright (C) 2020 myst6re                                               #
#    Copyright (C) 2020 Chris Rizzitello                                      #
#    Copyright (C) 2020 John Pritchard                                        #
#    Copyright (C) 2026 Julian Xhokaxhiu                                      #
#                                                                             #
#    This file is part of FFNx                                                #
#                                                                             #
#    FFNx is free software: you can redistribute it and/or modify             #
#    it under the terms of the GNU General Public License as published by     #
#    the Free Software Foundation, either version 3 of the License            #
#                                                                             #
#    FFNx is distributed in the hope that it will be useful,                  #
#    but WITHOUT ANY WARRANTY; without even the implied warranty of           #
#    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the            #
#    GNU General Public License for more details.                             #
#*****************************************************************************#

cmake_minimum_required(VERSION 4.2)
cmake_policy(SET CMP0091 NEW)

if(NOT DEFINED CMAKE_BUILD_TYPE)
  message(
    FATAL_ERROR "CMAKE_BUILD_TYPE must be set to continue building with cmake. \nExample: Add -DCMAKE_BUILD_TYPE=Release to your cmake command line.")
endif()
if(NOT DEFINED _DLL_VERSION OR NOT _DLL_VERSION)
  message(FATAL_ERROR "_DLL_VERSION must be set to continue building with cmake. \nExample: Add -D_DLL_VERSION=devel to your cmake command line.")
endif()

set(VCPKG_DISABLE_COMPILER_TRACKING 1)
set(VCPKG_INSTALL_OPTIONS "--clean-after-build" "--allow-unsupported")

set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} /NODEFAULTLIB:MSVCRT /NODEFAULTLIB:MSVCRTD /DEBUG:FULL /FORCE:MULTIPLE /IGNORE:4006,4075,4099,4217")

if(CMAKE_BUILD_TYPE MATCHES Debug)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDebug")
  set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /NODEFAULTLIB:LIBCMT")
else()
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
  set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /NODEFAULTLIB:LIBCMTD")
endif()

set(BGFX_SHADERC_OPENGL_FLAGS --profile 330)
set(BGFX_SHADERC_DIRECT3D_FLAGS --platform windows -p s_5_0)
set(BGFX_SHADERC_VULKAN_FLAGS --platform windows --profile spirv)

if(CMAKE_BUILD_TYPE MATCHES Release OR CMAKE_BUILD_TYPE MATCHES MinSizeRel)
  list(APPEND BGFX_SHADERC_DIRECT3D_FLAGS -O 3)
else()
  list(APPEND BGFX_SHADERC_DIRECT3D_FLAGS --debug -O 0)
  list(APPEND BGFX_SHADERC_VULKAN_FLAGS --debug)
endif()

option(FORCEHEAP "Force all allocation to our heap" OFF)
if(FORCEHEAP)
  add_definitions(-DNO_EXT_HEAP)
endif()

option(TRACEHEAP "Trace and keep count of every allocation made by this program" OFF)
if(TRACEHEAP)
  add_definitions(-DHEAP_DEBUG)
endif()

option(PROFILING "Enable Profiling" OFF)
if(PROFILING)
  add_definitions(-DPROFILE)
endif()

project(FFNx)

include("${CMAKE_SOURCE_DIR}/.cmake/format.cmake")

find_package(ZLIB REQUIRED)
find_package(BX REQUIRED)
find_package(BIMG REQUIRED)
find_package(BGFX REQUIRED)
find_package(FFMPEG REQUIRED)
find_package(MPG123 REQUIRED)
find_package(Vorbis CONFIG REQUIRED)
find_package(VGMSTREAM REQUIRED)
find_package(STACKWALKER REQUIRED)
find_package(pugixml CONFIG REQUIRED)
find_package(PNG REQUIRED)
find_package(directxtex CONFIG REQUIRED)
find_package(mimalloc CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(SOLOUD REQUIRED)
find_package(OPENPSF REQUIRED)
include("${CMAKE_SOURCE_DIR}/.cmake/steamworks.cmake")
find_package(xxHash CONFIG REQUIRED)
find_package(LZ4 REQUIRED)
find_package(CMakeRC CONFIG REQUIRED)
find_package(lfreist-hwinfo CONFIG REQUIRED)
find_package(cryptopp CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)

set(RELEASE_NAME "FFNx")

if(_DLL_VERSION STREQUAL "devel" OR _DLL_VERSION MATCHES "-")
  set(_DLL_RCVERSION "0,0,0,0")
  set(_DLL_RCSTRVERSION "0.0.0.0")
  set(PATCH_VALIDATE_ADDRESSES 1)
else()
  string(REPLACE "." "," _DLL_RCVERSION ${_DLL_VERSION})
  set(_DLL_RCSTRVERSION ${_DLL_VERSION})
endif()

# Choco driver
set(CHOCO_RELEASE_NAME "FFNx-Choco")
file(GLOB_RECURSE choco_source_files "${CMAKE_SOURCE_DIR}/choco/*.cpp")
add_library(${CHOCO_RELEASE_NAME} SHARED ${choco_source_files} ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
add_dependencies(${CHOCO_RELEASE_NAME} fmt)
target_include_directories(${CHOCO_RELEASE_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/choco")
target_link_libraries(${CHOCO_RELEASE_NAME} shlwapi)
target_compile_options(
  ${CHOCO_RELEASE_NAME}
  PRIVATE /DVERSION="${_DLL_VERSION}"
  PRIVATE /D_CRT_SECURE_NO_WARNINGS
  PRIVATE /DNOMINMAX
  PRIVATE /Zc:strictStrings-
  PRIVATE /Zc:__cplusplus
  PRIVATE /Zc:preprocessor
  PRIVATE /Qpar
  PRIVATE /MP)
target_compile_features(${CHOCO_RELEASE_NAME} PRIVATE cxx_std_20)
target_link_options(
  ${CHOCO_RELEASE_NAME}
  PRIVATE /PDBALTPATH:${CHOCO_RELEASE_NAME}.pdb
  PRIVATE /DEF:${CMAKE_SOURCE_DIR}/misc/${CHOCO_RELEASE_NAME}.def)

# Include all the source code files
file(GLOB_RECURSE source_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")

configure_file(misc/version.rc.in ${CMAKE_CURRENT_BINARY_DIR}/version.rc @ONLY)

cmrc_add_resource_library(
  ${RELEASE_NAME}-resources
  ALIAS
  ${RELEASE_NAME}::rc
  NAMESPACE
  ${RELEASE_NAME}
  ${CMAKE_CURRENT_SOURCE_DIR}/.logo/logo_nobg.png
  ${CMAKE_CURRENT_SOURCE_DIR}/misc/psx/chocobo_betting.bin
  ${CMAKE_CURRENT_SOURCE_DIR}/misc/psx/chocobo_results_digits.bin
  ${CMAKE_CURRENT_SOURCE_DIR}/misc/psx/highway_hud.bin
  ${CMAKE_CURRENT_SOURCE_DIR}/misc/psx/window_ja.bin)

add_library(${RELEASE_NAME} SHARED ${source_files} ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
ffnx_setup_steamworks(${RELEASE_NAME})
add_dependencies(${RELEASE_NAME} ${CHOCO_RELEASE_NAME} fmt)
target_include_directories(
  ${RELEASE_NAME}
  PRIVATE "${CMAKE_SOURCE_DIR}/src"
  PRIVATE ${FFMPEG_INCLUDE_DIRS}
  PRIVATE ${BX_INCLUDE_DIRS}
  PRIVATE ${BIMG_INCLUDE_DIRS}
  PRIVATE ${BGFX_INCLUDE_DIRS}
  PRIVATE ${SOLOUD_INCLUDE_DIRS}
  PRIVATE ${STACKWALKER_INCLUDE_DIRS}
  PRIVATE ${VGMSTREAM_INCLUDE_DIRS})
target_link_directories(${RELEASE_NAME} PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(
  ${RELEASE_NAME}
  ${RELEASE_NAME}::rc
  comctl32
  wintrust
  dbghelp
  shlwapi
  psapi
  dwmapi
  winmm
  SDL3::SDL3-static
  strmiids
  ZLIB::ZLIB
  PNG::PNG
  Microsoft::DirectXTex
  mimalloc-static
  imgui::imgui
  pugixml::pugixml
  tomlplusplus::tomlplusplus
  xxHash::xxhash
  lz4::lz4
  Vorbis::vorbisfile
  Vorbis::vorbis
  MPG123::libmpg123
  lfreist-hwinfo::hwinfo
  unofficial::stackwalker::StackWalker
  cryptopp::cryptopp
  ${BX_LIBRARIES}
  ${BIMG_LIBRARIES}
  ${BGFX_LIBRARIES}
  ${FFMPEG_LIBRARIES}
  openpsf::openpsf
  ${SOLOUD_LIBRARIES}
  ${VGMSTREAM_LIBRARIES})
target_compile_options(
  ${RELEASE_NAME}
  PRIVATE /DBX_CONFIG_DEBUG=1
  PRIVATE /DDIRECTINPUT_VERSION=0x0800
  PRIVATE /DVERSION="${_DLL_VERSION}"
  PRIVATE /D_CRT_SECURE_NO_WARNINGS
  PRIVATE /DNOMINMAX
  PRIVATE /Zc:strictStrings-
  PRIVATE /Zc:__cplusplus
  PRIVATE /Zc:preprocessor
  PRIVATE /Qpar
  PRIVATE /MP)
if(PATCH_VALIDATE_ADDRESSES)
  target_compile_definitions(${RELEASE_NAME} PRIVATE PATCH_VALIDATE_ADDRESSES)
endif()
target_compile_features(${RELEASE_NAME} PRIVATE cxx_std_20)
target_link_options(
  ${RELEASE_NAME}
  PRIVATE /PDBALTPATH:${RELEASE_NAME}.pdb
  PRIVATE /DEF:${CMAKE_SOURCE_DIR}/misc/${RELEASE_NAME}.def
  PRIVATE
    /MANIFESTDEPENDENCY:"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'"
)

# SHADER COMPILATION
set(FFNX_SHADERS
    "FFNx"
    "FFNx.lighting"
    "FFNx.shadowmap"
    "FFNx.field.shadow"
    "FFNx.overlay"
    "FFNx.post"
    "FFNx.post.ntscj"
    "FFNx.blit"
    "FFNx.yuvmovie"
    "FFNx.yuvmovie.truecolor")
# The 3D vertex shaders also get a skinned variant (smooth shaded only), built from the same source with
# SMOOTH_SKINNING defined, so ordinary draws carry no bone data
set(FFNX_SKINNED_SHADERS "FFNx" "FFNx.lighting" "FFNx.shadowmap")
set(SHADERC_EXECUTABLE "${CMAKE_BINARY_DIR}/vcpkg_installed/x86-windows-static/tools/bgfx/shadercRelease")
set(SHADER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin/shaders")
set(SHADER_LOG "${SHADER_OUTPUT_DIR}/shaderc.log")
add_custom_command(
  TARGET ${RELEASE_NAME}
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUTPUT_DIR}"
  COMMAND
    ${CMAKE_COMMAND}
    "-DSHADERC=${SHADERC_EXECUTABLE}"
    "-DSHADER_INCLUDE_DIR=${CMAKE_BINARY_DIR}/vcpkg_installed/x86-windows-static/include"
    "-DSHADER_SOURCE_DIR=${CMAKE_SOURCE_DIR}/misc"
    "-DSHADER_OUTPUT_DIR=${SHADER_OUTPUT_DIR}"
    "-DSHADER_LOG=${SHADER_LOG}"
    "-DFFNX_SHADERS=${FFNX_SHADERS}"
    "-DFFNX_SKINNED_SHADERS=${FFNX_SKINNED_SHADERS}"
    "-DBGFX_SHADERC_OPENGL_FLAGS=${BGFX_SHADERC_OPENGL_FLAGS}"
    "-DBGFX_SHADERC_VULKAN_FLAGS=${BGFX_SHADERC_VULKAN_FLAGS}"
    "-DBGFX_SHADERC_DIRECT3D_FLAGS=${BGFX_SHADERC_DIRECT3D_FLAGS}"
    -P
    ${CMAKE_SOURCE_DIR}/.cmake/compile_shaders.cmake
  VERBATIM)

# List .gitkeep files to remove them on INSTALL
file(GLOB_RECURSE HEXT_GIT_KEEP_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/misc/ ${CMAKE_CURRENT_SOURCE_DIR}/misc/hext/ff8/**/.gitkeep)
list(TRANSFORM HEXT_GIT_KEEP_FILES PREPEND ${CMAKE_BINARY_DIR}/bin/)

# INSTALL
add_custom_command(
  TARGET ${RELEASE_NAME}
  POST_BUILD
  COMMAND
    echo Preparing ${RELEASE_NAME} ${_DLL_VERSION} release...
    # ensure bin directory exists
  COMMAND
    ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin
    # License
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/COPYING.TXT ${CMAKE_BINARY_DIR}/bin
    # .dll
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_BUILD_TYPE}/${RELEASE_NAME}.dll ${CMAKE_BINARY_DIR}/bin
    # choco .dll
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_BUILD_TYPE}/${CHOCO_RELEASE_NAME}.dll ${CMAKE_BINARY_DIR}/bin
    # rename choco .dll to AF4DN.P
  COMMAND
    ${CMAKE_COMMAND} -E rename ${CMAKE_BINARY_DIR}/bin/${CHOCO_RELEASE_NAME}.dll ${CMAKE_BINARY_DIR}/bin/AF4DN.P
    # .pdb
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_BUILD_TYPE}/${RELEASE_NAME}.pdb ${CMAKE_BINARY_DIR}/bin
    # .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.toml ${CMAKE_BINARY_DIR}/bin
    # multibyte .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.multibyte.toml
    ${CMAKE_BINARY_DIR}/bin/data/${RELEASE_NAME}.multibyte.toml
    # FF7.reg
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/FF7.reg ${CMAKE_BINARY_DIR}/bin
    # FF8.reg
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/FF8.reg ${CMAKE_BINARY_DIR}/bin
    # hext
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/misc/hext ${CMAKE_BINARY_DIR}/bin/hext
  COMMAND
    ${CMAKE_COMMAND} -E rm ${HEXT_GIT_KEEP_FILES}
    # ambient .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.ambient.toml ${CMAKE_BINARY_DIR}/bin/ambient/config.toml
    # lighting .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.lighting.toml ${CMAKE_BINARY_DIR}/bin/lighting/config.toml
    # SFX .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.SFX.toml ${CMAKE_BINARY_DIR}/bin/sfx/config.toml
    # Music .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.music.toml ${CMAKE_BINARY_DIR}/bin/music/vgmstream/config.toml
    # Voice .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.voice.toml ${CMAKE_BINARY_DIR}/bin/voice/config.toml
    # Vibrate field .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.vibrate.ff8.field.toml ${CMAKE_BINARY_DIR}/bin/vibrate/ff8/field.toml
    # Vibrate world .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.vibrate.ff8.world.toml ${CMAKE_BINARY_DIR}/bin/vibrate/ff8/world.toml
    # Vibrate battle .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.vibrate.ff8.battle.toml ${CMAKE_BINARY_DIR}/bin/vibrate/ff8/battle.toml
    # time cycle .toml
  COMMAND
    ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/${RELEASE_NAME}.time.toml ${CMAKE_BINARY_DIR}/bin/time/config.toml
    # Gamut LUTS
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/glut_ntscj_to_srgb.png ${CMAKE_BINARY_DIR}/bin/shaders
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/glut_inverse_ntscj_to_srgb.png ${CMAKE_BINARY_DIR}/bin/shaders
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/misc/glut_inverse_ntscj_to_smptec.png ${CMAKE_BINARY_DIR}/bin/shaders)

# CPU INFO
add_custom_command(
  TARGET ${CHOCO_RELEASE_NAME}
  PRE_BUILD
    # Get CPU info
  COMMAND
    ${CMAKE_BINARY_DIR}/vcpkg_installed/x86-windows-static/tools/cpuinfo/cpu-info
    # Get CPU ISA supported instructions
  COMMAND ${CMAKE_BINARY_DIR}/vcpkg_installed/x86-windows-static/tools/cpuinfo/isa-info)

if("$ENV{FFNX_WINE_HOST_SYSTEM}" STREQUAL "Darwin")
  include("${CMAKE_SOURCE_DIR}/.cmake/summonkit.cmake")
endif()

if(CMAKE_HOST_WIN32 AND NOT DEFINED ENV{FFNX_WINE_HOST_SYSTEM})
  include("${CMAKE_SOURCE_DIR}/.cmake/windows.cmake")
endif()
