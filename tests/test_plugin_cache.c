/* Unit tests for the FT2.CFG plug-in cache parser (src/ft2_plugin_cache.c).
** Run via ctest; needs no SDL and no platform code. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ft2_plugin_cache.h"

static int failures = 0;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define CACHE_MAGIC "FT2VST3"
#define CACHE_MAGIC_LEN 8

static void fill_info(vst3PluginInfo_t *info, const char *name, int32_t kind, int32_t format)
{
	memset(info, 0, sizeof(*info));
	strncpy(info->name, name, sizeof(info->name) - 1);
	strncpy(info->vendor, "Vendor", sizeof(info->vendor) - 1);
	strncpy(info->category, "Fx", sizeof(info->category) - 1);
	strncpy(info->subCategories, "Distortion", sizeof(info->subCategories) - 1);
	strncpy(info->version, "1.0", sizeof(info->version) - 1);
	strncpy(info->classID, "CAFEBABE", sizeof(info->classID) - 1);
	strncpy(info->modulePath, "/usr/plugins/x.vst3", sizeof(info->modulePath) - 1);
	info->kind = kind;
	info->format = format;
}

static void write_cache_header(FILE *f, uint32_t version, uint32_t count, uint32_t recordSize)
{
	fwrite(CACHE_MAGIC, 1, CACHE_MAGIC_LEN, f);
	fwrite(&version, 4, 1, f);
	fwrite(&count, 4, 1, f);
	fwrite(&recordSize, 4, 1, f);
}

static void test_v2_roundtrip(void)
{
	vst3PluginInfo_t infos[2];
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&infos[0], "Compressor", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);
	fill_info(&infos[1], "MegaSynth", VST3_PLUGIN_INSTRUMENT, VST3_PLUGIN_FORMAT_VST2);

	write_cache_header(f, 2, 2, (uint32_t)sizeof(vst3PluginInfo_t));
	fwrite(infos, sizeof(vst3PluginInfo_t), 2, f);

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(count == 2);
	if (count == 2 && loaded != NULL)
	{
		CHECK(strcmp(loaded[0].name, "Compressor") == 0);
		CHECK(loaded[0].kind == VST3_PLUGIN_EFFECT);
		CHECK(loaded[0].format == VST3_PLUGIN_FORMAT_VST3);
		CHECK(strcmp(loaded[1].name, "MegaSynth") == 0);
		CHECK(loaded[1].kind == VST3_PLUGIN_INSTRUMENT);
		CHECK(loaded[1].format == VST3_PLUGIN_FORMAT_VST2);
	}

	free(loaded);
	fclose(f);
}

static void test_v1_legacy_records(void)
{
	vst3PluginInfo_t info;
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();
	const uint32_t legacySize = (uint32_t)(sizeof(vst3PluginInfo_t) - sizeof(int32_t));

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&info, "LegacyVerb", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);

	// v1 records stop after `kind`; the format field does not exist yet
	write_cache_header(f, 1, 1, legacySize);
	fwrite(&info, legacySize, 1, f);

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(count == 1);
	if (count == 1 && loaded != NULL)
	{
		CHECK(strcmp(loaded[0].name, "LegacyVerb") == 0);
		CHECK(loaded[0].kind == VST3_PLUGIN_EFFECT);
		CHECK(loaded[0].format == VST3_PLUGIN_FORMAT_VST3); // filled in by the parser
	}

	free(loaded);
	fclose(f);
}

static void test_bad_magic(void)
{
	vst3PluginInfo_t *loaded = (vst3PluginInfo_t *)0x1;
	uint32_t count = 99;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	write_cache_header(f, 2, 0, (uint32_t)sizeof(vst3PluginInfo_t));
	// overwrite the magic
	rewind(f);
	fwrite("XXXXXXXX", 1, 8, f);

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(loaded == NULL);
	CHECK(count == 0);

	fclose(f);
}

static void test_bad_version(void)
{
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	write_cache_header(f, 3, 0, (uint32_t)sizeof(vst3PluginInfo_t));
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(loaded == NULL);

	fclose(f);
}

static void test_wrong_record_size(void)
{
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	// v2 cache claiming the legacy record size
	write_cache_header(f, 2, 1, (uint32_t)(sizeof(vst3PluginInfo_t) - sizeof(int32_t)));
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(loaded == NULL);

	fclose(f);
}

static void test_count_mismatch(void)
{
	vst3PluginInfo_t info;
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&info, "X", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);
	write_cache_header(f, 2, 1, (uint32_t)sizeof(vst3PluginInfo_t));
	fwrite(&info, sizeof(vst3PluginInfo_t), 1, f);
	fwrite("EXTRA!", 1, 6, f); // byteCount will not match 20 + count*recordSize

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(loaded == NULL);

	fclose(f);
}

static void test_truncated_file(void)
{
	vst3PluginInfo_t infos[2];
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&infos[0], "A", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);
	fill_info(&infos[1], "B", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);

	// header claims two records but only one follows
	write_cache_header(f, 2, 2, (uint32_t)sizeof(vst3PluginInfo_t));
	fwrite(&infos[0], sizeof(vst3PluginInfo_t), 1, f);

	const uint32_t claimed = 20 + 2 * (uint32_t)sizeof(vst3PluginInfo_t);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, claimed, &loaded, &count));
	CHECK(loaded == NULL);

	fclose(f);
}

static void test_bad_kind(void)
{
	vst3PluginInfo_t info;
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&info, "Weird", 42, VST3_PLUGIN_FORMAT_VST3); // kind out of range
	write_cache_header(f, 2, 1, (uint32_t)sizeof(vst3PluginInfo_t));
	fwrite(&info, sizeof(vst3PluginInfo_t), 1, f);

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(loaded == NULL);

	fclose(f);
}

static void test_unterminated_name_is_terminated(void)
{
	vst3PluginInfo_t info;
	vst3PluginInfo_t *loaded = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_info(&info, "NoNul", VST3_PLUGIN_EFFECT, VST3_PLUGIN_FORMAT_VST3);
	memset(info.name, 'A', sizeof(info.name)); // no terminator at all

	write_cache_header(f, 2, 1, (uint32_t)sizeof(vst3PluginInfo_t));
	fwrite(&info, sizeof(vst3PluginInfo_t), 1, f);

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(count == 1);
	if (count == 1 && loaded != NULL)
	{
		CHECK(loaded[0].name[sizeof(loaded[0].name) - 1] == '\0');
		CHECK(strlen(loaded[0].name) == sizeof(loaded[0].name) - 1);
	}

	free(loaded);
	fclose(f);
}

static void test_empty_cache(void)
{
	vst3PluginInfo_t *loaded = (vst3PluginInfo_t *)0x1;
	uint32_t count = 99;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	write_cache_header(f, 2, 0, (uint32_t)sizeof(vst3PluginInfo_t));
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2pluginCacheParse(f, (uint32_t)byteCount, &loaded, &count));
	CHECK(count == 0);
	CHECK(loaded == NULL);

	fclose(f);
}

int main(void)
{
	test_v2_roundtrip();
	test_v1_legacy_records();
	test_bad_magic();
	test_bad_version();
	test_wrong_record_size();
	test_count_mismatch();
	test_truncated_file();
	test_bad_kind();
	test_unterminated_name_is_terminated();
	test_empty_cache();

	if (failures > 0)
	{
		fprintf(stderr, "test_plugin_cache: %d check(s) failed\n", failures);
		return 1;
	}

	printf("test_plugin_cache: all checks passed\n");
	return 0;
}
