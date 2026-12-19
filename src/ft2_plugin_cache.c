#include <stdlib.h>
#include <string.h>

#include "ft2_plugin_cache.h"

#define FT2CACHE_HEADER_SIZE (8 + 4 + 4 + 4) // magic + version + count + recordSize

bool ft2pluginCacheParse(FILE *file, uint32_t byteCount, vst3PluginInfo_t **outPlugins, uint32_t *outCount)
{
	const uint8_t expectedMagic[8] = { 'F', 'T', '2', 'V', 'S', 'T', '3', 0 };
	uint8_t magic[8];
	uint32_t version, count, recordSize;
	uint32_t legacyRecordSize, i;
	vst3PluginInfo_t *loaded;

	if (outPlugins != NULL)
		*outPlugins = NULL;
	if (outCount != NULL)
		*outCount = 0;

	if (file == NULL || outPlugins == NULL || outCount == NULL)
		return false;

	if (byteCount < FT2CACHE_HEADER_SIZE ||
		fread(magic, sizeof(magic), 1, file) != 1 ||
		fread(&version, sizeof(version), 1, file) != 1 ||
		fread(&count, sizeof(count), 1, file) != 1 ||
		fread(&recordSize, sizeof(recordSize), 1, file) != 1 ||
		memcmp(magic, expectedMagic, sizeof(magic)) != 0 ||
		(version != 1 && version != 2))
	{
		return false;
	}

	// version 1 was written before VST2 support and has no format field
	legacyRecordSize = (uint32_t)(sizeof(vst3PluginInfo_t) - sizeof(int32_t));
	if ((version == 1 && recordSize != legacyRecordSize) ||
		(version == 2 && recordSize != sizeof(vst3PluginInfo_t)) ||
		count > (byteCount - FT2CACHE_HEADER_SIZE) / recordSize ||
		(uint64_t)FT2CACHE_HEADER_SIZE + (uint64_t)count * recordSize != byteCount)
	{
		return false;
	}

	loaded = (count > 0) ? (vst3PluginInfo_t *)calloc(count, sizeof(vst3PluginInfo_t)) : NULL;
	if (count > 0 && loaded == NULL)
		return false;

	if (version == 1)
	{
		// raw legacy records: copy recordSize bytes, the trailing format field
		// stays zeroed and is filled in below
		for (i = 0; i < count; ++i)
		{
			if (fread((uint8_t *)loaded + (size_t)i * sizeof(vst3PluginInfo_t), recordSize, 1, file) != 1)
			{
				free(loaded);
				return false;
			}
		}
	}
	else
	{
		if (count > 0 && fread(loaded, sizeof(vst3PluginInfo_t), count, file) != count)
		{
			free(loaded);
			return false;
		}
	}

	for (i = 0; i < count; ++i)
	{
		loaded[i].name[sizeof(loaded[i].name) - 1] = '\0';
		loaded[i].vendor[sizeof(loaded[i].vendor) - 1] = '\0';
		loaded[i].category[sizeof(loaded[i].category) - 1] = '\0';
		loaded[i].subCategories[sizeof(loaded[i].subCategories) - 1] = '\0';
		loaded[i].version[sizeof(loaded[i].version) - 1] = '\0';
		loaded[i].classID[sizeof(loaded[i].classID) - 1] = '\0';
		loaded[i].modulePath[sizeof(loaded[i].modulePath) - 1] = '\0';

		if (version == 1)
			loaded[i].format = VST3_PLUGIN_FORMAT_VST3;

		if (loaded[i].kind < VST3_PLUGIN_EFFECT || loaded[i].kind > VST3_PLUGIN_OTHER ||
			loaded[i].format < VST3_PLUGIN_FORMAT_VST3 || loaded[i].format > VST3_PLUGIN_FORMAT_VST2)
		{
			free(loaded);
			return false;
		}
	}

	*outPlugins = loaded;
	*outCount = count;
	return true;
}
