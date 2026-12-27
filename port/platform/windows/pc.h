// The PC (Windows) front end: shared declarations.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#include "port.h"

#define PC_NAME 64

extern char g_pc_dir[];                // the data folder (next to the program), UTF-8
const wchar_t *pc_wide(const char *s); // UTF-8 to UTF-16, in one of a few rotating buffers

// mods.c
const char *pc_vcdiff_apply(const char *source_path, const char *patch_path, const char *out_path);
void pc_mod_path(const char *name, char *out, size_t size);
int pc_mod_list(char names[][PC_NAME], int max);
void pc_mod_name_for(const char *file, char *out, size_t size);
const char *pc_mod_add(const char *patch, const char *base_rom, const char *name);
void pc_mod_remove(const char *name);
const char *pc_mod_rom(const char *base_rom, const char *name, char *out, size_t size);
