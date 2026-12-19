#include <SDL2/SDL.h>

#include "ft2_vst3.h"
#include "ft2_xmv.h"

bool vst3AddSearchPath(const char *pathUTF8) { (void)pathUTF8; return false; }
bool vst3ScanDirectory(const char *pathUTF8) { (void)pathUTF8; return false; }
bool vst3Scan(void) { return false; }
uint32_t vst3GetPluginCount(void) { return 0; }
bool vst3GetPluginInfo(uint32_t index, vst3PluginInfo_t *info) { (void)index; (void)info; return false; }
bool vst3WritePluginCache(FILE *file) { (void)file; return true; } // no cache, but not a save error
bool vst3ReadPluginCache(FILE *file, uint32_t byteCount) { (void)file; (void)byteCount; return false; }
uint32_t vst3GetInstrumentPluginCount(void) { return 0; }
bool vst3GetInstrumentPluginName(uint32_t index, char *name, uint32_t nameSize) { (void)index; (void)name; (void)nameSize; return false; }
uint32_t vst3GetEffectPluginCount(void) { return 0; }
bool vst3GetEffectPluginName(uint32_t index, char *name, uint32_t nameSize) { (void)index; (void)name; (void)nameSize; return false; }
bool vst3GetInstrumentPluginLabel(uint32_t index, char *label, uint32_t labelSize) { (void)index; (void)label; (void)labelSize; return false; }
bool vst3GetEffectPluginLabel(uint32_t index, char *label, uint32_t labelSize) { (void)index; (void)label; (void)labelSize; return false; }

void vst3ProcessEffects(uint32_t numSamples, float *left, float *right) { (void)numSamples; (void)left; (void)right; }
int32_t vst3GetMasterEffectCount(void) { return 0; }
bool vst3GetMasterEffectInfo(int32_t slot, char *name, uint32_t nameSize, int32_t *pluginIndex, bool *bypassed) { (void)slot; (void)name; (void)nameSize; (void)pluginIndex; (void)bypassed; return false; }
bool vst3AddMasterEffect(int32_t pluginIndex) { (void)pluginIndex; return false; }
bool vst3RemoveMasterEffect(int32_t slot) { (void)slot; return false; }
bool vst3SetMasterEffectBypass(int32_t slot, bool bypassed) { (void)slot; (void)bypassed; return false; }
bool vst3OpenMasterEffectEditor(int32_t slot) { (void)slot; return false; }

int32_t vst3GetInstrumentEffectCount(uint8_t instrument) { (void)instrument; return 0; }
bool vst3GetInstrumentEffectInfo(uint8_t instrument, int32_t slot, char *name, uint32_t nameSize, int32_t *pluginIndex, bool *bypassed) { (void)instrument; (void)slot; (void)name; (void)nameSize; (void)pluginIndex; (void)bypassed; return false; }
bool vst3AddInstrumentEffect(uint8_t instrument, int32_t pluginIndex) { (void)instrument; (void)pluginIndex; return false; }
bool vst3RemoveInstrumentEffect(uint8_t instrument, int32_t slot) { (void)instrument; (void)slot; return false; }
bool vst3SetInstrumentEffectBypass(uint8_t instrument, int32_t slot, bool bypassed) { (void)instrument; (void)slot; (void)bypassed; return false; }
bool vst3OpenInstrumentEffectEditor(uint8_t instrument, int32_t slot) { (void)instrument; (void)slot; return false; }

int32_t vst3GetAssignedInstrument(uint8_t instrument) { (void)instrument; return -1; }
bool vst3AssignInstrument(uint8_t instrument, int32_t pluginIndex) { (void)instrument; (void)pluginIndex; return false; }
bool vst3OpenInstrumentEditor(uint8_t instrument) { (void)instrument; return false; }
bool vst3GetAssignedInstrumentInfo(uint8_t instrument, vst3PluginInfo_t *info) { (void)instrument; (void)info; return false; } // no instances in this build

int32_t vst3InstrumentNoteOn(uint8_t instrument, uint8_t note, float velocity) { (void)instrument; (void)note; (void)velocity; return -1; }
void vst3InstrumentNoteOff(uint8_t instrument, uint8_t note, int32_t noteId) { (void)instrument; (void)note; (void)noteId; }
void vst3AllNotesOff(void) { }
void vst3ProcessInstruments(uint32_t numSamples, float *mixLeft, float *mixRight) { (void)numSamples; (void)mixLeft; (void)mixRight; }

uint32_t vst3GetScopeSamples(uint8_t instrument, float *dest, uint32_t maxSamples) { (void)instrument; (void)dest; (void)maxSamples; return 0; }
float vst3GetScopePeak(uint8_t instrument) { (void)instrument; return 0.0f; }
void vst3SetRenderSoloInstrument(int32_t instrument) { (void)instrument; }
void vst3SetSampleRate(float sampleRate) { (void)sampleRate; }

void vst3GetScanProgress(vst3ScanProgress_t *progress) { (void)progress; }
void vst3ResetScanProgress(void) { }
uint32_t vst3GetSkippedPluginCount(void) { return 0; }
bool vst3GetSkippedPluginInfo(uint32_t index, vst3SkippedPlugin_t *info) { (void)index; (void)info; return false; }
uint32_t vst3GetLastScanError(char *buffer, uint32_t bufferSize) { (void)buffer; (void)bufferSize; return 0; }
uint32_t vst3GetLastLoadError(char *buffer, uint32_t bufferSize) { (void)buffer; (void)bufferSize; return 0; }

void vst3ScannerWorkerMain(void) { }
void vst3Cleanup(void) { }

/* .xmv chunk passthrough: this build cannot host plug-ins, but a loaded chunk
** is parsed and stored, then written back verbatim on the next save so
** re-saving a song on a non-Windows build never drops the plug-in references
** that were authored on Windows.
**
** pending  = chunk parsed for the load that is currently in flight
** carry    = committed chunk of the song that is currently loaded
** (mirrors the Windows host's pending/carry split, see ft2_vst3.cpp) */
static SDL_SpinLock xmvLock; // static zero-init = unlocked
static ft2xmvEntry_t *xmvPending = NULL;
static uint32_t xmvPendingCount = 0;
static bool xmvPendingValid = false;
static ft2xmvEntry_t *xmvCarry = NULL;
static uint32_t xmvCarryCount = 0;

bool vst3ReadSongVstChunk(FILE *file, uint32_t byteCount)
{
	ft2xmvEntry_t *entries = NULL;
	uint32_t count = 0;
	const bool ok = ft2xmvParseChunk(file, byteCount, &entries, &count);

	SDL_AtomicLock(&xmvLock);
	ft2xmvFreeEntries(xmvPending, xmvPendingCount);
	xmvPending = ok ? entries : NULL;
	xmvPendingCount = ok ? count : 0;
	xmvPendingValid = ok;
	SDL_AtomicUnlock(&xmvLock);

	return ok;
}

bool vst3WriteSongVstChunk(FILE *file)
{
	bool ok;
	uint32_t i;

	if (file == NULL)
		return false;

	SDL_AtomicLock(&xmvLock);
	ok = ft2xmvWriteHeader(file, xmvCarryCount);
	for (i = 0; ok && i < xmvCarryCount; ++i)
		ok = ft2xmvWriteEntry(file, &xmvCarry[i].ref, xmvCarry[i].state);
	SDL_AtomicUnlock(&xmvLock);

	return ok;
}

bool vst3ApplySongVstChunk(void)
{
	SDL_AtomicLock(&xmvLock);
	// a newly loaded song replaces the previous song's chunk
	ft2xmvFreeEntries(xmvCarry, xmvCarryCount);
	xmvCarry = xmvPendingValid ? xmvPending : NULL;
	xmvCarryCount = xmvPendingValid ? xmvPendingCount : 0;
	if (!xmvPendingValid)
	{
		ft2xmvFreeEntries(xmvPending, xmvPendingCount);
		xmvPending = NULL;
		xmvPendingCount = 0;
	}
	xmvPending = NULL;
	xmvPendingCount = 0;
	xmvPendingValid = false;
	SDL_AtomicUnlock(&xmvLock);

	return false; // no plug-in instances in this build
}

void vst3DiscardSongVstChunk(void)
{
	SDL_AtomicLock(&xmvLock);
	// only drop the chunk of the load that failed; the committed chunk of the
	// currently loaded song must survive a failed subsequent load
	if (xmvPendingValid)
	{
		ft2xmvFreeEntries(xmvPending, xmvPendingCount);
		xmvPending = NULL;
		xmvPendingCount = 0;
	}
	xmvPendingValid = false;
	SDL_AtomicUnlock(&xmvLock);
}
