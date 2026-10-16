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
    CREATOR "Mmba"
)
