# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)

# Mamba's version, alone on its line: x.y.z and the stage letter (d, a, b,
# none for a final version); the non-release number counts the commits since
# this line last changed (.claude/rules/versioning.md).
set(MAMBA_VERSION 0.7.1d)
string(REGEX REPLACE "[dab]$" "" MAMBA_VERSION_NUMBER "${MAMBA_VERSION}")
project(Mamba VERSION ${MAMBA_VERSION_NUMBER} LANGUAGES C ASM)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Retro68")
    message(FATAL_ERROR "Configure with the Retro68 toolchain (see CMakeUserPresets.json)")
endif()

add_compile_options(-m68000 -Wall -Wextra)
# System globals live at low absolute addresses: without this parameter,
# GCC 12 wrongly reports them as out-of-bounds accesses.
add_compile_options(--param=min-pagesize=0)
add_link_options(-m68000)

# libsmb2 (submodule external/libsmb2, LGPL 2.1 for lib/ and include/),
# built without modifying its sources: config.h and MacTCP sockets from
# src/smb2port, newlib's integer printf family (probe of note ST-02).
file(GLOB SMB2_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/external/libsmb2/lib/*.c)
# Patches from patches/libsmb2 are applied to copies in the build directory,
# which stays untouched: a patched header is placed before the submodule
# headers, a patched source file replaces the original in the library.
set(SMB2_PATCHED ${CMAKE_CURRENT_BINARY_DIR}/smb2-patched)
# Emptied first: a copy left by a patch since removed would still shadow the
# submodule's file.
file(REMOVE_RECURSE ${SMB2_PATCHED})
file(MAKE_DIRECTORY ${SMB2_PATCHED})
foreach(SMB2_PAIR
        "0004-sha256-68k-block.patch:lib/sha224-256.c"
        "0005-skip-reply-signature-check.patch:lib/socket.c"
        "0006-guest-session-unsigned.patch:lib/libsmb2.c"
        "0007-no-error-strings.patch:lib/init.c")
    string(REPLACE ":" ";" SMB2_PAIR "${SMB2_PAIR}")
    list(GET SMB2_PAIR 0 SMB2_PATCH_NAME)
    list(GET SMB2_PAIR 1 SMB2_FILE)
    get_filename_component(SMB2_FILE_NAME ${SMB2_FILE} NAME)
    set(SMB2_PATCH ${CMAKE_CURRENT_SOURCE_DIR}/patches/libsmb2/${SMB2_PATCH_NAME})
    set(SMB2_ORIGINAL ${CMAKE_CURRENT_SOURCE_DIR}/external/libsmb2/${SMB2_FILE})
    execute_process(
        COMMAND patch -s -o ${SMB2_PATCHED}/${SMB2_FILE_NAME} ${SMB2_ORIGINAL} ${SMB2_PATCH}
        RESULT_VARIABLE SMB2_PATCH_RESULT)
    if(NOT SMB2_PATCH_RESULT EQUAL 0)
        message(FATAL_ERROR "libsmb2 patch does not apply: ${SMB2_PATCH}")
    endif()
    if(SMB2_FILE MATCHES "\\.c$")
        list(REMOVE_ITEM SMB2_SOURCES ${SMB2_ORIGINAL})
        list(APPEND SMB2_SOURCES ${SMB2_PATCHED}/${SMB2_FILE_NAME})
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SMB2_PATCH} ${SMB2_ORIGINAL})
endforeach()
# SHA-256 block compression in 68000 assembly (patch 0004, MAMBA_SHA256_BLOCK):
# the HMAC of signed replies bounded the reading throughput.
# random_source.c: the random source libsmb2 asks for (smb2_set_random_provider),
# none being known on the Macintosh.
# SMB2_NO_PASSWORD_FILE (patch 0007): no NTLM_USER_FILE, which has no meaning
# on a classic Macintosh and pulls in stdio.
function(smb2_library name)
    add_library(${name} STATIC ${SMB2_SOURCES} src/smb2port/sha256_68k.s
        src/smb2port/random_source.c)
    target_include_directories(${name} BEFORE PRIVATE ${SMB2_PATCHED})
    # SMB2_MAX_VECTORS: 32, libsmb2's default since 736b9eb, kept explicit
    # because the libsmb2 block is sized for it; a Mamba compound request
    # (CREATE, READ, CLOSE) uses about ten.
    target_compile_definitions(${name} PRIVATE HAVE_CONFIG_H _FILE_OFFSET_BITS=64 SMB2_MAX_VECTORS=32
        MAMBA_SHA256_BLOCK SMB2_NO_PASSWORD_FILE
        "_U_=__attribute__((unused))" asprintf=asiprintf vasprintf=vasiprintf
        snprintf=sniprintf vsnprintf=vsniprintf sprintf=siprintf)
    target_compile_options(${name} PRIVATE -Os -w -ffunction-sections -fdata-sections
        -include ${CMAKE_CURRENT_SOURCE_DIR}/src/smb2port/socket_shim.h)
    target_include_directories(${name} PRIVATE src/smb2port external/libsmb2/lib
        external/libsmb2/include/smb2)
    target_include_directories(${name} PUBLIC external/libsmb2/include)
endfunction()
# smb2mac keeps the text of the error messages, which MambaTest prints and the
# diagnostic profile keeps for a future use; smb2mac_quiet, for the production
# profile, drops it (patch 0007, src/smb2port/no_error_strings.h,
# docs/en/notes/mm-04-libsmb2-error-strings.md).
smb2_library(smb2mac)
smb2_library(smb2mac_quiet)
target_compile_definitions(smb2mac_quiet PRIVATE SMB2_NO_ERROR_STRINGS)
# SHELL: keeps the option whole; CMake would merge two plain -include options.
target_compile_options(smb2mac_quiet PRIVATE
    "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/src/smb2port/no_error_strings.h")

# Transport and memory, shared by the extension and the test application.
set(MAMBA_NET_SOURCES src/net/tcp_stream.c src/net/socket_shim.c src/net/discovery.c
    src/net/discovery_packets.c)
set(MAMBA_MEMORY_SOURCES src/memory/block_allocator.c src/memory/malloc_redirect.c)
set(MAMBA_INCLUDES src/extension src/net src/memory src/smb2port)

# Test application: results on the modem port, no hook.
file(GLOB TEST_APP_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/test_app/*.c)
add_application(MambaTest ${TEST_APP_SOURCES} ${MAMBA_NET_SOURCES} ${MAMBA_MEMORY_SOURCES}
    CREATOR "Mmba")
target_include_directories(MambaTest PRIVATE ${MAMBA_INCLUDES} src/test_app)
target_link_libraries(MambaTest smb2mac)
target_link_options(MambaTest PRIVATE -Wl,--gc-sections)

# Extensions: a flat code resource (--mac-flat) turned into an INIT by Rez
# (as in Retro68's SystemExtension sample). MambaTrace is the diagnostic
# profile (RAM volume, 400-entry trace log); Mamba is the production profile
# (MAMBA_PRODUCTION): no RAM volume, smaller private stack and libsmb2 block,
# its own sysz.
file(GLOB EXTENSION_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/extension/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/extension/ram_volume/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/extension/smb_volume/*.c)
# Version (.claude/rules/versioning.md): the 'vers' 1 resource included by
# the .r files and the long version of the disk, from MAMBA_VERSION and
# git, regenerated at each build, rewritten only when they change.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_target(MambaVersion
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-version.py
            ${MAMBA_VERSION} ${CMAKE_CURRENT_BINARY_DIR}/version.r
            ${CMAKE_CURRENT_BINARY_DIR}/version.txt
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/version.r ${CMAKE_CURRENT_BINARY_DIR}/version.txt)

# Icons (assets/icon/README.md): the volume icon of the .Mamba driver and,
# the same, the 'ICN#' of the "Mamba" file's bundle shown by the Chooser,
# with their masks, from the pixel source of assets/icon; and the resource
# fork of the "Icon\r" file that gives the SMB volume its colour icon under
# System 7.
set(MAMBA_ICONS ${CMAKE_CURRENT_BINARY_DIR}/volume_icon.h ${CMAKE_CURRENT_BINARY_DIR}/custom_icon_fork.h
    ${CMAKE_CURRENT_BINARY_DIR}/file_icon.r)
add_custom_command(
    OUTPUT ${MAMBA_ICONS}
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-icons.py ${MAMBA_ICONS}
    DEPENDS scripts/make-icons.py assets/icon/mamba-32.txt assets/icon/mamba-colour-32.txt)
add_custom_target(MambaIcons DEPENDS ${MAMBA_ICONS})

# Guest login in the Chooser (docs/en/notes/ch-07-guest-login.md): off by
# default, a Mac server shows guests no share without settings that are hard
# to get right; the option builds the dialog and the driver with it.
option(MAMBA_GUEST_LOGIN "Offer a guest login in the Chooser" OFF)
set(MAMBA_GUEST_DEFINES)
set(MAMBA_GUEST_REZ)
if(MAMBA_GUEST_LOGIN)
    set(MAMBA_GUEST_DEFINES MAMBA_GUEST_LOGIN)
    set(MAMBA_GUEST_REZ -DMAMBA_GUEST_LOGIN)
endif()

function(mamba_init name smb2_lib)
    add_executable(${name} ${EXTENSION_SOURCES} ${MAMBA_NET_SOURCES} ${MAMBA_MEMORY_SOURCES})
    target_include_directories(${name} PRIVATE ${MAMBA_INCLUDES} ${CMAKE_CURRENT_BINARY_DIR})
    add_dependencies(${name} MambaIcons)
    target_compile_definitions(${name} PRIVATE MAMBA_BLOCK_NO_LAZY ${MAMBA_GUEST_DEFINES} ${ARGN})
    target_link_libraries(${name} ${smb2_lib})
    set_target_properties(${name} PROPERTIES OUTPUT_NAME ${name}.flt
        LINK_FLAGS "-Wl,--mac-flat -Wl,--gc-sections")
    set(rez_defines)
    foreach(d ${ARGN})
        list(APPEND rez_defines -D${d})
    endforeach()
    add_custom_command(
        OUTPUT ${name}.bin
        COMMAND ${REZ} -I${REZ_INCLUDE_PATH} -I${CMAKE_CURRENT_BINARY_DIR} ${rez_defines}
                ${CMAKE_CURRENT_SOURCE_DIR}/src/extension/mamba_init.r
                -o ${name}.bin -t INIT -c Mmba
        DEPENDS ${name} src/extension/mamba_init.r ${CMAKE_CURRENT_BINARY_DIR}/version.r)
    add_custom_target(${name}_INIT ALL DEPENDS ${name}.bin)
    add_dependencies(${name}_INIT MambaVersion)
endfunction()
mamba_init(MambaTrace smb2mac)
mamba_init(MambaInit smb2mac_quiet MAMBA_PRODUCTION)

# Chooser entry: an RDEV file whose 'PACK' -4096 device package is a flat
# code resource (src/chooser/chooser.c, Inside Macintosh IV-216); a pascal
# function gets an upper-case symbol, hence the entry name.
add_executable(MambaChooser src/chooser/chooser.c)
set_target_properties(MambaChooser PROPERTIES OUTPUT_NAME MambaChooser.flt
    LINK_FLAGS "-Wl,--mac-flat -Wl,-eMAMBA_CHOOSER")
target_include_directories(MambaChooser PRIVATE src/extension)
target_compile_definitions(MambaChooser PRIVATE ${MAMBA_GUEST_DEFINES})
add_custom_command(
    OUTPUT MambaChooser.bin
    COMMAND ${REZ} -I${REZ_INCLUDE_PATH} -I${CMAKE_CURRENT_BINARY_DIR} ${MAMBA_GUEST_REZ}
            ${CMAKE_CURRENT_SOURCE_DIR}/src/chooser/mamba_chooser.r
            -o MambaChooser.bin -t RDEV -c Mmbc
    DEPENDS MambaChooser src/chooser/mamba_chooser.r ${CMAKE_CURRENT_BINARY_DIR}/version.r
            ${CMAKE_CURRENT_BINARY_DIR}/file_icon.r)
add_custom_target(MambaChooser_RDEV ALL DEPENDS MambaChooser.bin)
add_dependencies(MambaChooser_RDEV MambaVersion)

# The delivered file, "Mamba": one RDEV file holding the Chooser entry and
# the production extension, whose INIT the system runs at startup from an
# RDEV file as from an INIT file (docs/en/notes/ch-06-single-file.md).
# MambaTrace (diagnostic) and MambaChooser stay separate for the bench.
add_custom_command(
    OUTPUT Mamba.bin
    COMMAND ${REZ} -I${REZ_INCLUDE_PATH} -I${CMAKE_CURRENT_BINARY_DIR} ${MAMBA_GUEST_REZ}
            ${CMAKE_CURRENT_SOURCE_DIR}/src/chooser/mamba_chooser.r --copy MambaInit.bin
            -o Mamba.bin -t RDEV -c Mmbc
    DEPENDS MambaChooser MambaInit_INIT ${CMAKE_CURRENT_BINARY_DIR}/MambaInit.bin
            src/chooser/mamba_chooser.r ${CMAKE_CURRENT_BINARY_DIR}/version.r
            ${CMAKE_CURRENT_BINARY_DIR}/file_icon.r)
add_custom_target(Mamba_RDEV ALL DEPENDS Mamba.bin)
add_dependencies(Mamba_RDEV MambaVersion)

# Distribution disk: the "Mamba" file and the "Lisez-moi" document on an
# 800 KB HFS floppy (scripts/make-disk.py), with
# the hfsutils of the Retro68 toolchain, next to Rez.
get_filename_component(RETRO68_BIN ${REZ} DIRECTORY)
add_custom_command(
    OUTPUT Mamba.dsk
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-disk.py
            ${RETRO68_BIN} Mamba.bin
            ${CMAKE_CURRENT_SOURCE_DIR}/src/disk/Lisez-moi.txt Mamba.dsk
            ${CMAKE_CURRENT_BINARY_DIR}/version.txt
    DEPENDS Mamba_RDEV ${CMAKE_CURRENT_BINARY_DIR}/Mamba.bin src/disk/Lisez-moi.txt
            scripts/make-disk.py ${CMAKE_CURRENT_BINARY_DIR}/version.txt)
add_custom_target(MambaDisk ALL DEPENDS Mamba.dsk)

# Full installer (docs/en/contributing/build.md): the kit installer/kit.yaml
# written by InstallerScript and MakeInstaller (retro68_makeinstaller) into
# MambaInstaller.hda, a 4 MB partitioned disk. Built only when
# MAKEINSTALLER_TOOLS gives the tools' build folder and installer-kit/, which
# Git ignores, holds Apple's Installer; the other components and both
# Network Software Installer floppies come from there too.
set(MAMBA_KIT ${CMAKE_CURRENT_SOURCE_DIR}/installer-kit)
if(EXISTS "${MAMBA_KIT}/Installer 4.0.3.bin")
    set(APPLE_INSTALLER "${MAMBA_KIT}/Installer 4.0.3.bin" CACHE FILEPATH "Apple's Installer 4.0.3, in MacBinary")
    set(MAKEINSTALLER_DRIVER_FROM "${MAMBA_KIT}/driver-template.hda" CACHE FILEPATH
        "A partitioned disk image whose driver the .hda disks take")
endif()
list(APPEND CMAKE_MODULE_PATH "${MAKEINSTALLER_TOOLS}")
include(add_installer OPTIONAL RESULT_VARIABLE MAMBA_ADD_INSTALLER)
if(NOT MAMBA_ADD_INSTALLER)
    message(STATUS "No full installer: MAKEINSTALLER_TOOLS does not give the build folder of retro68_makeinstaller")
elseif(NOT EXISTS "${MAMBA_KIT}/Installer 4.0.3.bin")
    message(STATUS "No full installer: installer-kit/ does not hold its components")
else()
    add_installer(MambaInstaller KIT installer/kit.yaml SCRIPT "Mamba Installer Script.bin" SIZE 4M DISKS hda
                  SOURCES ${CMAKE_CURRENT_BINARY_DIR} ${MAMBA_KIT} ${CMAKE_CURRENT_SOURCE_DIR}/installer
                  DEPENDS Mamba_RDEV)
endif()
