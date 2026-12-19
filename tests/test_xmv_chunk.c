/* Unit tests for the .xmv chunk parser/writer (src/ft2_xmv.c).
** Run via ctest; needs no SDL and no platform code. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ft2_xmv.h"

static int failures = 0;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static void fill_ref(vst3SongRef_t *ref, uint8_t instrument, const char *name, const char *classID)
{
	memset(ref, 0, sizeof(*ref));
	ref->instrument = instrument;
	ref->reserved[0] = VST3_PLUGIN_FORMAT_VST3;
	strncpy(ref->name, name, sizeof(ref->name) - 1);
	strncpy(ref->vendor, "TestVendor", sizeof(ref->vendor) - 1);
	strncpy(ref->classID, classID, sizeof(ref->classID) - 1);
	strncpy(ref->modulePath, "C:/plugins/test.vst3", sizeof(ref->modulePath) - 1);
}

static void test_roundtrip(void)
{
	static const uint8_t stateA[7] = { 1, 2, 3, 4, 5, 6, 7 };
	static const uint8_t stateB[3] = { 9, 8, 7 };
	vst3SongRef_t refA, refB;
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_ref(&refA, 1, "SynthOne", "ABC123");
	refA.stateSize = sizeof(stateA);
	fill_ref(&refB, 42, "SynthTwo", "DEF456");
	refB.stateSize = sizeof(stateB);

	CHECK(ft2xmvWriteHeader(f, 2));
	CHECK(ft2xmvWriteEntry(f, &refA, stateA));
	CHECK(ft2xmvWriteEntry(f, &refB, stateB));

	const long byteCount = ftell(f);
	CHECK(byteCount > 0);
	rewind(f);

	CHECK(ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(count == 2);
	if (count == 2 && entries != NULL)
	{
		CHECK(entries[0].ref.instrument == 1);
		CHECK(strcmp(entries[0].ref.name, "SynthOne") == 0);
		CHECK(strcmp(entries[0].ref.classID, "ABC123") == 0);
		CHECK(entries[0].ref.stateSize == sizeof(stateA));
		CHECK(entries[0].state != NULL);
		CHECK(entries[0].state != NULL && memcmp(entries[0].state, stateA, sizeof(stateA)) == 0);

		CHECK(entries[1].ref.instrument == 42);
		CHECK(strcmp(entries[1].ref.name, "SynthTwo") == 0);
		CHECK(entries[1].ref.stateSize == sizeof(stateB));
		CHECK(entries[1].state != NULL && memcmp(entries[1].state, stateB, sizeof(stateB)) == 0);
	}

	ft2xmvFreeEntries(entries, count);
	fclose(f);
}

static void test_empty_chunk(void)
{
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 123;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	CHECK(ft2xmvWriteHeader(f, 0));
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(count == 0);
	CHECK(entries == NULL);

	ft2xmvFreeEntries(entries, count);
	fclose(f);
}

static void write_header_bytes(FILE *f, const char *magic, uint32_t version, uint32_t count)
{
	fwrite(magic, 1, 8, f);
	fwrite(&version, 4, 1, f);
	fwrite(&count, 4, 1, f);
}

static void test_bad_magic(void)
{
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	write_header_bytes(f, "NOTXMVST", VST3_XM_CHUNK_VERSION, 0);
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(entries == NULL);
	CHECK(count == 0);

	fclose(f);
}

static void test_bad_version(void)
{
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	write_header_bytes(f, VST3_XM_CHUNK_MAGIC, VST3_XM_CHUNK_VERSION + 1, 0);
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(entries == NULL);

	fclose(f);
}

static void test_count_too_large(void)
{
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	// more entries than instrument slots can exist
	write_header_bytes(f, VST3_XM_CHUNK_MAGIC, VST3_XM_CHUNK_VERSION, MAX_VST3_INSTRUMENTS + 1);
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(entries == NULL);

	fclose(f);
}

static void test_truncated_state(void)
{
	vst3SongRef_t ref;
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_ref(&ref, 1, "Big", "XYZ");
	ref.stateSize = 100; // declares 100 state bytes but none follow

	CHECK(ft2xmvWriteHeader(f, 1));
	fwrite(&ref, sizeof(ref), 1, f); // record only, the 100 declared state bytes are missing

	const long byteCount = ftell(f);
	rewind(f);

	CHECK(!ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(entries == NULL);
	CHECK(count == 0);

	fclose(f);
}

static void test_short_header(void)
{
	ft2xmvEntry_t *entries = (ft2xmvEntry_t *)0x1; // must be overwritten
	uint32_t count = 99;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	// fewer bytes than the 16-byte chunk header
	CHECK(!ft2xmvParseChunk(f, 8, &entries, &count));
	CHECK(entries == NULL);
	CHECK(count == 0);

	fclose(f);
}

static void test_trailing_garbage_is_ignored(void)
{
	vst3SongRef_t ref;
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	fill_ref(&ref, 3, "Keep", "KEEP1");
	ref.stateSize = 0;

	CHECK(ft2xmvWriteHeader(f, 1));
	CHECK(ft2xmvWriteEntry(f, &ref, NULL));
	const char junk[10] = "junkjunk!";
	fwrite(junk, 1, sizeof(junk), f);

	const long byteCount = ftell(f);
	rewind(f);

	// the parser stops after `count` records; extra bytes belong to the caller
	CHECK(ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(count == 1);
	CHECK(entries != NULL && entries[0].ref.instrument == 3);
	CHECK(entries != NULL && entries[0].state == NULL);

	ft2xmvFreeEntries(entries, count);
	fclose(f);
}

static void test_out_of_range_instrument_is_kept(void)
{
	vst3SongRef_t ref;
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	FILE *f = tmpfile();

	CHECK(f != NULL);
	if (f == NULL)
		return;

	// junk record: the parser reports it, applying/filtering is the caller's job
	fill_ref(&ref, 200, "Junk", "JUNK1");
	ref.stateSize = 0;

	CHECK(ft2xmvWriteHeader(f, 1));
	CHECK(ft2xmvWriteEntry(f, &ref, NULL));
	const long byteCount = ftell(f);
	rewind(f);

	CHECK(ft2xmvParseChunk(f, (uint32_t)byteCount, &entries, &count));
	CHECK(count == 1);
	CHECK(entries != NULL && entries[0].ref.instrument == 200);

	ft2xmvFreeEntries(entries, count);
	fclose(f);
}

int main(void)
{
	test_roundtrip();
	test_empty_chunk();
	test_bad_magic();
	test_bad_version();
	test_count_too_large();
	test_truncated_state();
	test_short_header();
	test_trailing_garbage_is_ignored();
	test_out_of_range_instrument_is_kept();

	if (failures > 0)
	{
		fprintf(stderr, "test_xmv_chunk: %d check(s) failed\n", failures);
		return 1;
	}

	printf("test_xmv_chunk: all checks passed\n");
	return 0;
}
