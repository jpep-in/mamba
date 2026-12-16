/* Copyright (C) 2026  Jonathan Pepin
 *
 * libsmb2 without the text of its error messages, for the production
 * profile (docs/en/notes/mm-04-libsmb2-error-strings.md).
 *
 * The extension never reads that text (smb2_get_error), only the NT status
 * and the error code returned to its callbacks. The messages, the NT status
 * names and the formatting code took about 40 KB of system heap. These
 * macros keep every call, so the NT status is still recorded, and replace the
 * format and its arguments by an empty string, or by a one-space string when
 * the message was not empty: smb2_set_error clears the NT status only for an
 * empty message. The arguments, all without side effects, are not evaluated.
 *
 * Included first in every libsmb2 file of that build, with
 * SMB2_NO_ERROR_STRINGS defined, after the declarations it replaces; the
 * definitions in lib/init.c name the functions in parentheses, so they are
 * not expanded (patch 0007).
 */
#ifndef MAMBA_NO_ERROR_STRINGS_H
#define MAMBA_NO_ERROR_STRINGS_H

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "smb2/smb2.h"
#include "smb2/libsmb2.h"
#include "libsmb2-private.h"

#define MAMBA_FIRST_ARG(first, ...) first
#define MAMBA_QUIET_TEXT(...) ((MAMBA_FIRST_ARG(__VA_ARGS__, ""))[0] ? " " : "")

#define smb2_set_error(smb2, ...) \
    (smb2_set_error)((smb2), MAMBA_QUIET_TEXT(__VA_ARGS__))
#define smb2_set_nterror(smb2, status, ...) \
    (smb2_set_nterror)((smb2), (status), "")

#endif
