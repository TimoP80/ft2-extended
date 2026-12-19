#include <stdlib.h>
#include <string.h>

#include "ft2_xmv.h"

#define FT2XMV_HEADER_SIZE (8 + 4 + 4) // magic + version + count
#define FT2XMV_MAX_STATE_SIZE (64u * 1024u * 1024u)

bool ft2xmvParseChunk(FILE *file, uint32_t byteCount, ft2xmvEntry_t **entries, uint32_t *count)
{
	uint8_t magic[8];
	uint32_t version = 0, numEntries = 0;
	uint32_t remaining;
	ft2xmvEntry_t *parsed;
	uint32_t i;

	if (entries != NULL)
		*entries = NULL;
	if (count != NULL)
		*count = 0;

	if (file == NULL || entries == NULL || count == NULL || byteCount < FT2XMV_HEADER_SIZE)
		return false;

	if (fread(magic, sizeof(magic), 1, file) != 1 ||
		fread(&version, sizeof(version), 1, file) != 1 ||
		fread(&numEntries, sizeof(numEntries), 1, file) != 1)
	{
		return false;
	}

	if (memcmp(magic, VST3_XM_CHUNK_MAGIC, sizeof(magic)) != 0 ||
		version != VST3_XM_CHUNK_VERSION || numEntries > MAX_VST3_INSTRUMENTS)
	{
		return false;
	}

	remaining = byteCount - FT2XMV_HEADER_SIZE;

	parsed = (numEntries > 0) ? (ft2xmvEntry_t *)calloc(numEntries, sizeof(ft2xmvEntry_t)) : NULL;
	if (numEntries > 0 && parsed == NULL)
		return false;

	for (i = 0; i < numEntries; ++i)
	{
		if (remaining < sizeof(vst3SongRef_t) ||
			fread(&parsed[i].ref, sizeof(vst3SongRef_t), 1, file) != 1)
		{
			ft2xmvFreeEntries(parsed, numEntries);
			return false;
		}
		remaining -= (uint32_t)sizeof(vst3SongRef_t);

		// never trust on-disk strings
		parsed[i].ref.name[sizeof(parsed[i].ref.name) - 1] = '\0';
		parsed[i].ref.vendor[sizeof(parsed[i].ref.vendor) - 1] = '\0';
		parsed[i].ref.classID[sizeof(parsed[i].ref.classID) - 1] = '\0';
		parsed[i].ref.modulePath[sizeof(parsed[i].ref.modulePath) - 1] = '\0';

		if (parsed[i].ref.stateSize > remaining || parsed[i].ref.stateSize > FT2XMV_MAX_STATE_SIZE)
		{
			ft2xmvFreeEntries(parsed, numEntries);
			return false;
		}

		if (parsed[i].ref.stateSize > 0)
		{
			parsed[i].state = (uint8_t *)malloc(parsed[i].ref.stateSize);
			if (parsed[i].state == NULL)
			{
				ft2xmvFreeEntries(parsed, numEntries);
				return false;
			}
			if (fread(parsed[i].state, 1, parsed[i].ref.stateSize, file) != parsed[i].ref.stateSize)
			{
				ft2xmvFreeEntries(parsed, numEntries);
				return false;
			}
			remaining -= parsed[i].ref.stateSize;
		}
	}

	*entries = parsed;
	*count = numEntries;
	return true;
}

void ft2xmvFreeEntries(ft2xmvEntry_t *entries, uint32_t count)
{
	uint32_t i;

	if (entries == NULL)
		return;

	for (i = 0; i < count; ++i)
		free(entries[i].state);

	free(entries);
}

bool ft2xmvWriteHeader(FILE *file, uint32_t count)
{
	const uint8_t magic[8] = { 'F', 'T', '2', 'V', 'S', 'T', 'X', 'M' };
	const uint32_t version = VST3_XM_CHUNK_VERSION;

	if (file == NULL)
		return false;

	return fwrite(magic, sizeof(magic), 1, file) == 1 &&
		fwrite(&version, sizeof(version), 1, file) == 1 &&
		fwrite(&count, sizeof(count), 1, file) == 1;
}

bool ft2xmvWriteEntry(FILE *file, const vst3SongRef_t *ref, const uint8_t *state)
{
	if (file == NULL || ref == NULL)
		return false;

	if (fwrite(ref, sizeof(*ref), 1, file) != 1)
		return false;

	if (ref->stateSize > 0)
	{
		if (state == NULL)
			return false;
		if (fwrite(state, 1, ref->stateSize, file) != ref->stateSize)
			return false;
	}

	return true;
}
