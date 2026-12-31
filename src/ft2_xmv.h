/* Platform-neutral .xmv chunk reader/writer.
**
** An .xmv file is a normal .XM module followed by a trailing chunk:
**   "FT2VSTXM" (8 bytes), uint32 version, uint32 count,
**   then `count` packed vst3SongRef_t records, each followed by
**   ref.stateSize bytes of raw plug-in state.
**
** This module only parses/serializes bytes - it never loads plug-ins - so it
** can be unit-tested on any platform and is shared by the Windows host
**(src/ft2_vst3.cpp) and the no-op stub (src/ft2_vst3_stub.c), which stores
** the parsed chunk and writes it back so re-saving on a non-Windows build
** does not drop references authored on Windows.
*/

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "ft2_vst3.h" // vst3SongRef_t + VST3_XM_CHUNK_* constants

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
	vst3SongRef_t ref;
	uint8_t *state; // ref.stateSize bytes (NULL when stateSize == 0); owned
} ft2xmvEntry_t;

/* Parses a chunk of `byteCount` bytes from `file` (the file position must be
** at the start of the chunk). On success, *entries receives a malloc'd array
** of *count entries (NULL when the chunk is valid but empty) which must be
** released with ft2xmvFreeEntries(). Returns false when the chunk is missing
** or malformed; *entries is then NULL and *count is 0. */
bool ft2xmvParseChunk(FILE *file, uint32_t byteCount, ft2xmvEntry_t **entries, uint32_t *count);

void ft2xmvFreeEntries(ft2xmvEntry_t *entries, uint32_t count);

/* Serializers: header first (with the final entry count), then each entry. */
bool ft2xmvWriteHeader(FILE *file, uint32_t count);
bool ft2xmvWriteEntry(FILE *file, const vst3SongRef_t *ref, const uint8_t *state);

#ifdef __cplusplus
}
#endif
