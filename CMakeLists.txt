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

# Application de diagnostic M0 : résultats sur le port modem, aucun hook.
add_application(MambaTest
    src/mambatest/MambaTest.c
    src/mactcp/MambaNet.c
    CREATOR "Mmba"
)
target_include_directories(MambaTest PRIVATE src/mambatrace src/mactcp)

# Extension d'observation : plus petit external file system. Ressource
# de code plate (--mac-flat), assemblée en INIT par Rez (méthode de l'exemple
# SystemExtension de Retro68).
add_executable(MambaTrace src/mambatrace/MambaTrace.c src/mambatrace/MambaTrace.h)
set_target_properties(MambaTrace PROPERTIES OUTPUT_NAME MambaTrace.flt LINK_FLAGS -Wl,--mac-flat)
add_custom_command(
    OUTPUT MambaTrace.bin
    COMMAND ${REZ} -I${REZ_INCLUDE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/src/mambatrace/MambaTrace.r
            -o MambaTrace.bin -t INIT -c Mmba
    DEPENDS MambaTrace src/mambatrace/MambaTrace.r)
add_custom_target(MambaTrace_INIT ALL DEPENDS MambaTrace.bin)
