# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)

project(Mamba VERSION 0.1.0 LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Retro68")
    message(FATAL_ERROR "Configurer avec la toolchain Retro68 (voir CMakeUserPresets.json)")
endif()

add_compile_options(-m68000 -Wall -Wextra)
# Les globales système vivent à des adresses absolues basses : sans ce
# paramètre, GCC 12 les signale à tort comme accès hors limites.
add_compile_options(--param=min-pagesize=0)
add_link_options(-m68000)

# libsmb2 (sous-module external/libsmb2, LGPL 2.1 pour lib/ et include/),
# compilée sans modifier ses sources : config.h et sockets MacTCP de
# src/smb2port, famille printf entière de newlib (sonde experiments/libsmb2).
file(GLOB SMB2_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/external/libsmb2/lib/*.c)
add_library(smb2mac STATIC ${SMB2_SOURCES})
# Correctifs de patches/libsmb2 appliqués à des copies dans le dossier de
# construction, placées avant les en-têtes du sous-module, qui reste intact.
set(SMB2_PATCHED ${CMAKE_CURRENT_BINARY_DIR}/smb2-patched)
file(MAKE_DIRECTORY ${SMB2_PATCHED})
foreach(SMB2_PAIR
        "0001-portable-endian-gros-boutiste.patch:portable-endian.h"
        "0002-max-vectors-reglable.patch:libsmb2-private.h")
    string(REPLACE ":" ";" SMB2_PAIR "${SMB2_PAIR}")
    list(GET SMB2_PAIR 0 SMB2_PATCH_NAME)
    list(GET SMB2_PAIR 1 SMB2_HEADER)
    set(SMB2_PATCH ${CMAKE_CURRENT_SOURCE_DIR}/patches/libsmb2/${SMB2_PATCH_NAME})
    execute_process(
        COMMAND patch -s -o ${SMB2_PATCHED}/${SMB2_HEADER}
                ${CMAKE_CURRENT_SOURCE_DIR}/external/libsmb2/include/${SMB2_HEADER} ${SMB2_PATCH}
        RESULT_VARIABLE SMB2_PATCH_RESULT)
    if(NOT SMB2_PATCH_RESULT EQUAL 0)
        message(FATAL_ERROR "Correctif libsmb2 non applicable : ${SMB2_PATCH}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SMB2_PATCH})
endforeach()
target_include_directories(smb2mac BEFORE PRIVATE ${SMB2_PATCHED})
# SMB2_MAX_VECTORS : 32 au lieu de 256 (correctif 0002) ; une requête composée
# de Mamba (CREATE, READ, CLOSE) en emploie une dizaine.
target_compile_definitions(smb2mac PRIVATE HAVE_CONFIG_H _FILE_OFFSET_BITS=64 SMB2_MAX_VECTORS=32
    "_U_=__attribute__((unused))" asprintf=asiprintf vasprintf=vasiprintf
    snprintf=sniprintf vsnprintf=vsniprintf sprintf=siprintf)
target_compile_options(smb2mac PRIVATE -Os -w -ffunction-sections -fdata-sections
    -include ${CMAKE_CURRENT_SOURCE_DIR}/src/smb2port/mamba_socket.h)
target_include_directories(smb2mac PRIVATE src/smb2port external/libsmb2/lib
    external/libsmb2/include/smb2)
target_include_directories(smb2mac PUBLIC external/libsmb2/include)

# Application de diagnostic : résultats sur le port modem, aucun hook.
add_application(MambaTest
    src/mambatest/MambaTest.c
    src/mactcp/MambaNet.c
    src/mactcp/MambaSocket.c
    src/mactcp/MambaArena.c
    src/mactcp/MambaMalloc.c
    CREATOR "Mmba"
)
target_include_directories(MambaTest PRIVATE src/mambatrace src/mactcp src/smb2port)
target_link_libraries(MambaTest smb2mac)
target_link_options(MambaTest PRIVATE -Wl,--gc-sections)

# Extensions : ressource de code plate (--mac-flat), assemblée en INIT par
# Rez (méthode de l'exemple SystemExtension de Retro68). MambaTrace est le
# profil de diagnostic (volume en mémoire, journal de 400 entrées) ; Mamba,
# le profil de production (MAMBA_PRODUCTION), sans volume en mémoire, avec
# pile privée et arène réduites et son propre sysz.
function(mamba_init name)
    add_executable(${name} src/mambatrace/MambaTrace.c src/mambatrace/MambaTrace.h
        src/mambatrace/MambaSMB.c src/mambatrace/MambaExt.c src/mactcp/MambaNet.c
        src/mactcp/MambaSocket.c src/mactcp/MambaArena.c src/mactcp/MambaMalloc.c)
    target_include_directories(${name} PRIVATE src/mactcp src/smb2port)
    target_compile_definitions(${name} PRIVATE MAMBA_ARENA_NO_LAZY ${ARGN})
    target_link_libraries(${name} smb2mac)
    set_target_properties(${name} PROPERTIES OUTPUT_NAME ${name}.flt
        LINK_FLAGS "-Wl,--mac-flat -Wl,--gc-sections")
    set(rez_defs)
    foreach(d ${ARGN})
        list(APPEND rez_defs -D${d})
    endforeach()
    add_custom_command(
        OUTPUT ${name}.bin
        COMMAND ${REZ} -I${REZ_INCLUDE_PATH} ${rez_defs}
                ${CMAKE_CURRENT_SOURCE_DIR}/src/mambatrace/MambaTrace.r
                -o ${name}.bin -t INIT -c Mmba
        DEPENDS ${name} src/mambatrace/MambaTrace.r)
    add_custom_target(${name}_INIT ALL DEPENDS ${name}.bin)
endfunction()
mamba_init(MambaTrace)
mamba_init(Mamba MAMBA_PRODUCTION)
