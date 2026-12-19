/* Platform-neutral parser for the plug-in cache block that saveConfig()
** appends to FT2.CFG (after the fixed-size config block).
**
** Cache layout: magic "FT2VST3\0", uint32 version (1 or 2), uint32 count,
** uint32 recordSize, then `count` records of recordSize bytes. Version 1
** records predate VST2 support and lack the trailing `format` field.
*/

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "ft2_vst3.h" // vst3PluginInfo_t

/* Parses `byteCount` bytes of cache data from `file`. On success returns a
** malloc'd array of *outCount records (*outPlugins may be NULL when the count
** is 0) that the caller must free(); on failure returns false with
** *outPlugins == NULL and *outCount == 0. All strings are force-terminated
** and kind/format values are range-checked. */
bool ft2pluginCacheParse(FILE *file, uint32_t byteCount, vst3PluginInfo_t **outPlugins, uint32_t *outCount);
