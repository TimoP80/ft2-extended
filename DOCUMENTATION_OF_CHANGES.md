# Documentation of Changes vs. Upstream FT2-Clone 2.28

**Baseline:** upstream `ft2-clone-2.28` (the `ft2-clone-2.28.zip` release from
16-bits.org).
**This tree:** the Windows-focused fork in this repository.
**Method:** `diff -u` of every file against a fresh unzip of that release
zip (downloaded from `https://16-bits.org/ft2.php`). Build-output directories
(`build/`, `obj/`, `third_party/vst3sdk/build`, `*.obj`, `*.tlog`, built
`release/win32|win64/*.exe`) were excluded. Timestamps were also used as a
cross-check: unmodified upstream files still carry `2026-10-29 19:44`,
modified/added files carry `2026-11-05` … `2026-11-18`.

> **Version-drift note:** this document was produced from a **2.28 baseline**,
> while the tree now reports `PROG_VER_STR "2.31"` (README: "merged up to
> v2.30"). Anything that changed upstream between 2.28 and 2.30 is *not*
> described here. Re-run the diff against a fresh 2.30 zip before trusting
> this file as a complete change list.

> Scope note: upstream README behavior (“XM player ported from original FT2”,
> improvements list, etc.) is unchanged. All changes below are additive to that
> baseline; no upstream feature was removed.

---

## 0. Change summary

| Area | What changed |
|---|---|
| Plug-in hosting (major) | New VST3 + VST2 hosts, per-instrument VST instruments, 4-slot per-instrument insert FX chains, 4-slot master VST effect chain, live plug-in search fields, multi-output VST2 support, editors, scanning, caching, `.xmv` song chunk. Windows-only; stub on other OSes. |
| True stereo samples (major) | `SAMPLE_STEREO` is now honored end-to-end instead of being downmixed: interleaved L/R storage, stereo mixer path, stereo waveform, stereo-aware fix/convert/delta, stereo sample loaders with “Keep stereo”, stereo-aware “Loop tempo” stretch. |
| Song format | New `.xmv` = plain `.xm` + trailing `FT2VSTXM` chunk with plug-in refs + presets. Disk Op save-mode, loader, saver, `xmv` extension registration. |
| Sample editor feature | New “Loop tempo” / “Loop beats (song tempo)” time-stretch tool (`Loop Stretch` box), works on mono and interleaved stereo samples. |
| Config/UI | New `CONFIG_SCREEN_VST3`, VST3 scan list + progress + skipped-report + master-FX panel, instrument-editor VST assignment popup, new pushbuttons/radiobuttons/scrollbars, mouse-wheel/click routing, keyboard shortcut remap. Scopes draw live VST output. WAV renderer solos per-channel VST. |
| Build system | `CMakeLists.txt` conditional VST sources, new `make-windows.bat` (LLVM-MinGW), `vs2026_project` updated for `third_party/vst3sdk`, `NOMINMAX`, new files. New `third_party/vst3sdk/` checkout. |
| Portability/small fixes | `SMP_DAT_OFFSET`/`SAMPLE_PAD_LENGTH` doubled for interleaved taps, `PATH_MAX` guard, `--ft2-vst3-scan-worker` early CLI path, Ctrl+F11/F12 shortcut reshuffle, stereo sysreq “Keep stereo” option. |
| Sample/mod loaders | S3M stereo planar→interleaved fix, XM stereo-length fix (no more flag strip), WAV/AIFF/FLAC/MP3/OGG keep-stereo paths, `STEREO_SAMPLE_KEEP_STEREO=4`. |

Files changed (35): `CMakeLists.txt`, `make-windows.bat` (new), `vs2026_project/...vcxproj{,.filters}`,
`src/ft2_header.h`, `ft2_main.c`, `ft2_config.{c,h}`, `ft2_audio.{c,h}`, `ft2_replayer.{c,h}`,
`mixer/ft2_mix.{c,h}`, `ft2_diskop.{c,h}`, `ft2_module_loader.c`, `ft2_module_saver.{c,h}`,
`ft2_inst_ed.{c,h}`, `ft2_sample_ed.{c,h}`, `ft2_sample_ed_features.c`,
`ft2_sample_loader.h`, `ft2_trim.c`, `ft2_video.c`, `ft2_keyboard.c`, `ft2_mouse.c`,
`ft2_pushbuttons.{c,h}`, `ft2_radiobuttons.{c,h}`, `ft2_scrollbars.{c,h}`,
`ft2_sysreqs.c`, `ft2_wav_renderer.c`, `scopes/ft2_scopes.{c,h}`, `ft2_textboxes.{c,h}`,
`modloaders/ft2_load_{xm,s3m}.c`, `smploaders/ft2_load_{wav,aiff,flac,mp3,ogg}.c`.

Files added (8): `src/ft2_vst3.{cpp,h}` (~3500/185 lines), `src/ft2_vst2.{cpp,h}`
(~1050/425 lines), `src/ft2_plugin_instance.h` (80 lines), `src/ft2_vst3_stub.c`,
`src/ft2_vst_search.h` (shared plug-in list search state/helpers, ~30 lines),
`third_party/vst3sdk/` (full SDK), `make-windows.bat`,
`release/win32/tmp/` artifacts.

Post-review additions (section 10): `src/ft2_xmv.{h,c}`,
`src/ft2_plugin_cache.{h,c}`, `tests/` (two SDL-free unit tests),
`.github/workflows/ci.yml`. Removed: `src/ft2_vst3_stub.cpp` (orphan),
`release/macos/**` bundle and three tracked `SDL2.dll` build outputs.

Release v2.31 additions (section 11): `docs/` (HTML documentation site with
`index.html`, `style.css`, `capture.py` and 19 screenshots in `docs/shots/`),
`--docs-shots=<dir>` screenshot mode in `src/ft2_main.c`.

---

## 1. Build system and dependencies

### 1.1 `CMakeLists.txt` (rewritten)
- `cmake_minimum_required(VERSION 3.16)` (was 3.7).
- Options `FT2_BUILD_APP` / `FT2_BUILD_TESTS` (both default ON) so CI can build
  the SDL-free unit tests alone with `-DFT2_BUILD_APP=OFF`.
- Source list is a `file(GLOB ... CONFIGURE_DEPENDS)` over `src/` (plus
  `rtmidi/*.cpp`), so new `.c` files are picked up automatically.
- Windows: the glob's `ft2_vst3_stub.c` is filtered out and `ft2_vst3.cpp` /
  `ft2_vst2.cpp` appended (the stub and the real host define the same
  `vst3*()` symbols and must not coexist); vendored SDL2 from
  `vs2026_project/ft2-clone/sdl` is used; GUI subsystem (`WIN32_EXECUTABLE`).
- Non-Windows: SDL2 is found via `SDL2Config.cmake` imported targets, the
  classic `FindSDL2` variables, or pkg-config — in that order.
- `-O3 -ffast-math` are applied only to non-Debug builds (Debug keeps `-g`).

### 1.2 `make-windows.bat`
Standalone LLVM-MinGW build script. Toolchain resolution is now ordered:
`MINGW_PATH` environment variable → `x86_64-w64-mingw32-*` on `PATH` → the
default WinGet LLVM-MinGW path kept in the script. Include/library paths point
at the vendored SDL2 (`vs2026_project\ft2-clone\sdl\{include,lib64}`) instead of
the old machine-specific `../../ft2-clone-1.09_fix/...` location. The banner
version is parsed from `PROG_VER_STR` in `src/ft2_header.h` so it cannot drift.
It compiles every `src/*.c` (including the new `ft2_xmv.c` and
`ft2_plugin_cache.c`), `gfxdata`, `mixer`, `scopes`, `modloaders`, `smploaders`,
plus `ft2_vst3.cpp` / `ft2_vst2.cpp` (`-fexceptions`,
`-isystem third_party/vst3sdk`), `RtMidi.cpp` / `rtmidi_c.cpp`, `windres`
resource, then links statically (`-static -lmingw32 -lSDL2main -lSDL2 -mwindows
... -lwinmm -limm32 ...`) to `release\win64\ft2-clone-win64.exe` — the output
directory now matches the x86_64 toolchain (it used to say `win32`).

### 1.3 `vs2026_project/ft2-clone/ft2-clone.vcxproj{,.filters}`
- `IncludePath` += `../../third_party/vst3sdk` (all 4 configs).
- `PreprocessorDefinitions` += `NOMINMAX` (all configs; required by VST3 SDK + `<windows.h>`).
- New compile items: `src/ft2_vst2.cpp`, `src/ft2_vst3.cpp`.
- New header items: `src/ft2_vst2.h`, `src/ft2_vst3.h`, `src/ft2_plugin_instance.h`.

### 1.4 `third_party/vst3sdk/` (new)
Full Steinberg VST3 SDK checkout (`base/`, `pluginterfaces/`, `public.sdk/`,
`vstgui4/`, `cmake/`, etc.). Only headers + linked sources are used by
`ft2_vst3.cpp`; the directory also contains CMake build leftovers
(`CMakeFiles/`, `build/`) that are not part of the source change.

---

## 2. New plug-in hosting code

### 2.1 `src/ft2_plugin_instance.h` (new)
Format-agnostic C++ interface implemented by both hosts so tracker code does not
branch on VST2 vs VST3:

- `PluginHostTransport { playing, sampleRate, tempo, projectTimeSamples, projectTimeMusic }`
- `PluginLoadRequest { name, vendor, classID, modulePath, kind, effectMode, sampleRate }`
  (`classID` = VST3 class UID hex or VST2 unique-ID hex).
- `PluginHostInstance` virtuals: `initialize`, `setSampleRate`, `noteOn/noteOff/allNotesOff`,
  `process` (instruments, with scope ring buffer), `processEffect` (in-place L/R),
  `captureState/applyState`, `openEditor/closeEditor`, plus `latencySamples`,
  `outputChannelCount`, `renderedLeft()/renderedRight()`, `lastError()`.
- Constants: `PLUGIN_SCOPE_BUFFER_SIZE=2048`, `MAX_PLUGIN_LATENCY_SAMPLES=8192`,
  `MAX_WAV_RENDER_SAMPLES_PER_TICK=4096` fallback.

### 2.2 `src/ft2_vst3.h` (public C API used by the C tracker)
- Plug-in taxonomy: `VST3_PLUGIN_{EFFECT,INSTRUMENT,OTHER}`,
  `VST3_PLUGIN_FORMAT_{VST3,VST2}`; `vst3PluginInfo_t` (name/vendor/category/
  subCategories/version/classID/modulePath/kind/format); scan progress
  `vst3ScanProgress_t`; skipped-report `vst3SkippedPlugin_t` (max 256).
- Cache: `vst3{AddSearchPath,ScanDirectory,Scan,GetPluginCount/GetPluginInfo,Write/ReadPluginCache}`,
  instrument/effect filtered counts/names/labels (`"VST2  Name"` label prefix).
- Instruments: `vst3{GetAssignedInstrument,AssignInstrument,OpenInstrumentEditor}`,
  `vst3InstrumentNoteOn(note→noteId)/NoteOff/AllNotesOff`, `vst3ProcessInstruments`,
  scope taps `vst3GetScopeSamples/GetScopePeak`, solo filter `vst3SetRenderSoloInstrument`
  (`VST3_RENDER_ALL=-1`, `VST3_RENDER_NONE=-2`), `vst3SetSampleRate`.
- Instrument FX: `MAX_INSTRUMENT_EFFECTS=4`, `vst3{GetInstrumentEffectCount,
  GetInstrumentEffectInfo,AddInstrumentEffect,RemoveInstrumentEffect,
  SetInstrumentEffectBypass,OpenInstrumentEffectEditor}` — insert chains applied to the
  output of the VST instrument assigned to one instrument slot.
- Master FX: `MAX_VST3_MASTER_EFFECTS=4`, `vst3{ProcessEffects,GetMasterEffectCount,
  GetMasterEffectInfo,Add/RemoveMasterEffect,SetMasterEffectBypass,OpenMasterEffectEditor}`.
- Song chunk: `VST3_XM_CHUNK_MAGIC="FT2VSTXM"`, `VERSION=1`, packed `vst3SongRef_t
  { instrument, stateSize, name[128], vendor[128], classID[64], modulePath[512] }`;
  `vst3{Write,Read,Apply,Discard}SongVstChunk()`.
- Scan infra: `vst3{GetScanProgress,ResetScanProgress,GetSkippedPluginCount/Info,
  GetLastScanError/GetLastLoadError}`, `vst3ScannerWorkerMain()`, `vst3Cleanup()`.

### 2.3 `src/ft2_vst3.cpp` (~3560 lines, `_WIN32` only)
The orchestrator. Key design points (read from source):

- Hosts both formats through `PluginHostInstance`; VST2 instances are created via
  `ft2_vst2.h` when `info.format==VST3_PLUGIN_FORMAT_VST2`.
- Up to `MAX_VST3_INSTRUMENTS=131` instrument slots (mirrors FT2’s 1..130 + 0=none);
  per-slot `assignedInstrumentPlugins`, `instrumentInstances`, stereo delay lines for
  latency compensation, 2048-sample scope ring buffers.
- Per-instrument insert FX: `instrumentEffects[131][MAX_INSTRUMENT_EFFECTS]` chains, each
  slot holding its own instance, plug-in index and bypass flag. The chain runs inside
  `vst3ProcessInstruments()` on that instrument’s rendered stereo output, *before* the
  per-instrument latency-compensation delay. Chain latency (non-bypassed effects) is
  added to the instrument’s latency via `instrumentChainLatency()`, and the summed
  latency is re-evaluated in `updateLatencyCompensation()` when slots change — so dry
  mix and other instruments stay sample-aligned. The chains mirror the master FX model
  (contiguous slots, add appends, remove shifts down) and, like the master chain, are
  in-memory only (not stored in `.xmv`).
- Process-global unique `nextNoteId` so a stale note-off can never kill a new instance’s
  note after reassignment.
- Latency model: dry mix delayed by longest plug-in latency; each instrument delayed by
  the difference (fixed stereo delay lines, capped at 8192).
- Scanning is crash-isolated: main process spawns `--ft2-vst3-scan-worker` children
  (`FT2CLONE_VST3_SCAN_MODULE/RESULT` env vars), one module per worker; VST3 bundles
  (64-bit only) + plain VST2 DLLs (incl. `HKLM/HKCU\SOFTWARE\VST` registry + extra paths).
  Uninstantiable classes go to the skipped-report, not the list.
- Transport → VST3 process context (playing/tempo/sampleRate/project time); sample-rate
  changes propagated while audio is paused; WAV render uses solo filter + per-track passes.

### 2.4 `src/ft2_vst2.{cpp,h}` (~990 + 421 lines, `_WIN32` only)
Self-contained VST 2.4 host (SDK not redistributable, so `aeffect.h` ABI is
re-declared: `AEffect`, `ERect`, `VstEvents/MidiEvent/TimeInfo`, opcodes, flags,
categories). Features: `vst2EnumerateModule()` (safe open/close scan incl. shell DLLs
via `effShellGetNextPlugin`), `Vst2Instance : PluginHostInstance` (MIDI queue ×256,
`processReplacing`, chunk/bank state, latency via `effGetTailSize`/I/O props,
HWND editor with idle timer `FT2CloneVST2EditorWindow`, UTF-8 path handling).
Multi-output/multi-input plug-ins (e.g. drum machines with individual outs) are now
accepted up to `kMaxVst2Pins=64` pins: the first stereo (or mono) pair is mixed into the
tracker, every extra pin gets a real scratch buffer (`sizeIoBuffers()`, `auxInputBuffers`
/`auxOutputBuffers`) so a plug-in that writes all pins cannot overrun, and the extra
outputs are ignored. Previously anything outside 0..2 pins was rejected with
“Plug-in does not have a mono/stereo layout”.

### 2.5 `src/ft2_vst3_stub.c` (new; `ft2_vst3_stub.cpp` removed)
No-op implementations of the whole `ft2_vst3.h` API for non-Windows builds
(all return false/0; `WritePluginCache` returns true so config save is not an
error). Unlike the original stub, the `.xmv` passthrough functions are
functional: `ReadSongVstChunk`/`WriteSongVstChunk` forward the chunk bytes
through an in-memory buffer (guarded by an `SDL_SpinLock`), so a song saved on
Windows and loaded on Linux keeps its plugin chunk intact, and
`ApplySongVstChunk` returns false (nothing to apply) while discarding the
pending chunk. This includes the six per-instrument FX functions (count 0,
add/remove/bypass/editor return false), so the instrument-editor FX panel
simply renders as an empty chain. The orphaned `ft2_vst3_stub.cpp` was
deleted.

---

## 3. Core audio / mixer / replayer integration

### 3.1 `src/ft2_header.h`
- `#include "ft2_vst3.h"` on `_WIN32`.
- Interpolation tap padding doubled for interleaved stereo:
  `SMP_DAT_OFFSET ((MAX_LEFT_TAPS*2*2)+1)`, `SAMPLE_PAD_LENGTH (...+MAX_RIGHT_TAPS*2*2)`.
- `PATH_MAX` now guarded by `#ifndef PATH_MAX` (toolchain already defines it).

### 3.2 `src/ft2_main.c`
- First thing in `main()`: `--ft2-vst3-scan-worker` → `vst3ScannerWorkerMain(); return 0;`
  before SDL/config/window/single-instance setup so workers never touch user state.
- Shutdown: `vst3Cleanup()` before `closeAudio()/closeReplayer()/closeVideo()` so editors
  and message loop still exist while plug-ins unload.

### 3.3 `src/ft2_audio.{c,h}`
- `voice_t` += `isStereo`, `is16Bit` (interleaved L/R frames).
- `setVoiceSamplePosition()`: `revBase`/`leftEdgeTaps` scaled by `channelStride` (2 if stereo);
  stores flags on the voice.
- `doChannelMixing()`: stereo voices bypass `mixFuncTab` → `mixStereoVoice()` (both normal
  and fadeout voices).
- `mixReplayerTickToBuffer()` + audio-callback inner loop: after `doChannelMixing()` call
  `vst3ProcessInstruments()` then `vst3ProcessEffects()` on `fMixBufferL/R`.
- `setAudioFreq()` / `setBackOldAudioFreq()`: `vst3SetSampleRate()` while callback paused.

### 3.4 `src/mixer/ft2_mix.{c,h}` (+415 lines in `.c`)
New `mixStereoVoice()` + `stReadTap/stSincTap/stRenderSample` helpers and
`mixStereoVoiceNoLoop/Loop/PingPong` variants. Each L/R channel mixed to its own side;
runtime `audio.interpolationType` switch covers disabled/linear/quadratic/cubic/sinc8/sinc16.
Declared in `ft2_mix.h`.

### 3.5 `src/ft2_replayer.{c,h}`
- `sample_t.leftEdgeTapSamples8/16`: `MAX_TAPS*2` → `MAX_TAPS*3` (interleaved taps fit).
- `channel_t` += `vst3NoteId/vst3InstrNum/vst3NoteNum` (note-off routed to the plug-in+id
  that started it even if the channel changed instrument).
- New `vst3KeyOffChannel()` / `vst3NoteOnChannel()`; hooked into `resetSong()`
  (release before `memset`), `keyOff()`, `playSample()` (implicit cut + note-on before
  early sample-missing exits; `note>96` clamp moved earlier so VST still fires),
  `E8h` note-cut and `ECx` note-cut paths.
- `SAMPLE_LENGTH_BYTES` redefined via `SAMPLE_NUM_CHANNELS` / `SAMPLE_LENGTH_SAMPLES`
  (length/loopStart/loopLength are now *frame* counts; one frame = L+R).
- `delta2Samp()` / `samp2Delta()` rewritten for interleaved stereo (per-channel delta
  chains, `i+=2` stepping); old “downmix to mono” branches removed (see also `ft2_load_xm`).
- New `stereoPlanarToInterleaved()` helper (used by S3M loader).

---

## 4. Configuration persistence

`src/ft2_config.{c,h}` (+843 lines in `.c`): the `CONFIG_SCREEN_VST3` screen and the
plug-in cache appended to `FT2.CFG`.

- Loader tolerant of `1732 .. CONFIG_FILE_SIZE + 64 MiB`; reads first
  `min(fileSize, CONFIG_FILE_SIZE)` bytes as config, then `vst3ReadPluginCache(f, rest)`.
  Saver writes config then `vst3WritePluginCache(f)`; cache-write failure is a real save error.
- New UI state: `vst3ScanState/Succeeded/CompletionDrawn`, progress throttle,
  plugin/skipped selection, `vst3FxPanelShown/Selected/AvailableScroll`, geometry
  `VST3_LIST_*`, `CONFIG_VST3_CACHE_MAX_SIZE=64MiB`.
  This file also owns the shared plug-in search state (`vstSearchQuery`,
  `vstSearchHasQuery/Clear/Match`, `vstSearchSetChangedCallback`),
  `showVSTSearchBox()`/`hideVSTSearchBox()`, and the config page’s filtered index list
  (`rebuildVST3PluginFilter`, `vst3PluginFilter*`) — see §5 and `src/ft2_vst_search.h`.
  The search query is UI state only and is not saved to `FT2.CFG`.
- New functions (see `ft2_config.h`): `rbConfigVST3`, `configScanVST3Plugins`,
  `drawVST3PluginList`, `configToggleVST3SkippedReport`, `updateVST3ScanWindow`,
  `scrollVST3PluginListUp/Down`, `sbVST3PluginSetPos`, `testVST3PluginListMouseDown`,
  `configShowVST3FxPanel`, `configVST3FxEditor/Bypass/Remove/Close`,
  `testVST3FxPanelMouseDown`, `vst3FxPanelMouseWheel`.

---

## 5. User-interface changes

- **`ft2_inst_ed.{c,h}` (+~790 lines):** extended-instrument editor gains VST assignment
  row + 7-row popup list (`VST3_INST_LIST_*`, entry 0 = “(Off)”), scroll clamp, highlight of
  `vst3GetAssignedInstrument(curInstr)`, `drawInstEditorExt()` plugin-name field; popup
  closed on instrument change; hit-tests `testVST3Instrument{Selector,Editor,List}MouseDown()`
  + `vst3InstrumentListMouseWheel()`.
  The same editor gains the **per-instrument FX panel** (“Instrument VST FX:”, y=190, four
  18-px rows from y=208, `Byp` / `Edit` / `X` per row) drawn from `drawInstEditorExt()`, with
  `drawVST3InstrumentFxList`, `getVST3InstrumentFxCount`, `clampVST3InstrumentFxListScroll`,
  `openVST3InstrumentFxPicker()`, `testVST3InstrumentEffectsMouseDown()` and
  `vst3InstrumentEffectsMouseWheel()`. Both popups are mutually exclusive, close on editor
  close and on instrument change. The effect picker reuses the shared search field
  (`vstInstFxFilter`), and the instrument list was moved onto the same generic
  `vstPluginFilter_t` (`vstPluginListCount/Name`, `rebuildVstPluginFilter`,
  `vstPluginFilterIndex`) instead of its own statics.
- **New `src/ft2_vst_search.h` (+ `ft2_config.c` state):** one shared plug-in search query
  (`vstSearchQuery`, 32 chars, `vstSearchHasQuery/Clear/Match`, changed-callback hook) and
  one shared text box (`TB_VST_SEARCH`, `VST_SEARCH_W/H`) positioned by whichever list is
  open. Config VST3 page, Master FX panel, instrument picker and instrument FX picker all
  filter live on name/vendor while typing (`rebuildVST3PluginFilter`, per-list filters keep
  *real* plug-in indices so selection/details still work). `ft2_textboxes.c` re-notifies the
  owner list after every edit/char. Typed text never marks the song as modified.
- **`ft2_config.c` rendering (see §4):** VST3 list with scrollbar, `Re-scan` / `Master FX...` /
  `Skipped...` buttons, progress window, error box, skipped-report + details, 4-slot FX panel
  (`Editor/Bypass/Remove/Close` per slot).
- **`ft2_pushbuttons.{c,h}`:** new `PB_SAMP_EXT_LOOP_STRETCH` (“Loop tempo”) and 7
  `PB_CONFIG_VST3_*` buttons (`Re-scan`, `Master FX...`, `Skipped...`, FX `Editor/Bypass/Remove/Close`).
- **`ft2_radiobuttons.{c,h}`:** `RB_CONFIG_VST3` (config column shifted: layout 34→33,
  misc 50→48, VST3 at 63, MIDI 66→78); `RB_DISKOP_MOD_SAVEAS_XMV` (MOD/XM/XMV/WAV list).
- **`ft2_scrollbars.{c,h}`:** `SB_VST3_PLUGIN_SCROLL` (614,18,18×116, dynamic thumb, page 10).
- **`ft2_mouse.c`:** wheel routes to VST3 list / FX panel on config screen and to
  `vst3InstrumentEffectsMouseWheel()` then `vst3InstrumentListMouseWheel()` in the instrument
  editor; left-click order inserts `testVST3FxPanelMouseDown()`, then
  `testVST3InstrumentEffectsMouseDown()`, then the other instrument VST tests before
  text/push/checkbox handling, plus `testVST3PluginListMouseDown()` after scopes.
- **`ft2_keyboard.c`:** `Ctrl+F11` now opens `CONFIG_SCREEN_VST3`/`RB_CONFIG_VST3`
  (was MIDI); `Ctrl+F12` opens MIDI input (was unhandled there).
- **`ft2_video.c`:** per-frame `updateVST3ScanWindow()` while config screen shown.
- **`scopes/ft2_scopes.{c,h}` (+120 lines):** `scope_t` gains VST fields
  (`vst3/vst3Instrument/vst3SilentFrames`), `vst3ScopeOwner[]`; silent (>16 frames under
  `GetScopePeak()<0.0002`) blanks scope; new `drawVST3Scope()` min/max envelope from
  1024-sample live capture.
- **`ft2_diskop.{c,h}`:** `MOD_SAVE_MODE_XMV=2` (WAV shifts 2→3), `.xmv` extension handling,
  `rbDiskOpModSaveXmv()`, save-list rows MOD/XM/XMV/WAV.
- **`ft2_sysreqs.c`:** stereo-loader dialog gains 4th button “Keep stereo” (`SDLK_k`).

---

## 6. Module and sample file handling

### 6.1 `.xmv` song format
- `ft2_module_saver.c`: `saveXM()` → `saveXMInternal(filename, saveVstChunk)`;
  stereo sample headers doubled (`length/loopStart/loopLength <<=1` covers both channels);
  delta uses `SAMPLE_LENGTH_SAMPLES`; `saveXMV()` appends `vst3WriteSongVstChunk()`;
  `saveMusic()` dispatches XMV vs XM/MOD/WAV.
- `modloaders/ft2_load_xm.c`: trailing bytes after XM data → `vst3ReadSongVstChunk()`;
  stereo samples kept (`length/loopStart/loopLength >>=1` to frames, `reallocateSmpData`
  dealloc removed, `SAMPLE_STEREO` flag no longer stripped).
- `ft2_module_loader.c`: `.xmv` added to `supportedModExtensions`; `vst3DiscardSongVstChunk()`
  on failure paths; `vst3ApplySongVstChunk()` on main thread after successful load;
  `argv[0]=='-'` guard so `--ft2-vst3-scan-worker` is never treated as a module.

### 6.2 Stereo-aware loaders
- `ft2_sample_loader.h`: `STEREO_SAMPLE_KEEP_STEREO=4`.
- `smploaders/ft2_load_{wav,aiff}.c` (all bit depths), `flac/mp3/ogg`: new keep-stereo
  branch sets `SAMPLE_STEREO` and preserves interleaved frames; otherwise old
  left/right/mix behavior unchanged; length caps adjusted (`MAX_SAMPLE_LEN*2` samples,
  even frame counts).
- `modloaders/ft2_load_s3m.c`: stereo penalty fixed — `length` treated as frame count,
  `allocate/fread/conv` use `length*channels`, then `stereoPlanarToInterleaved()` + set
  `SAMPLE_STEREO` instead of downmix+shrink.

---

## 7. Sample editor and DSP tools

`src/ft2_sample_ed.{c,h}` (+~330 lines), `src/ft2_sample_ed_features.c` (+~430 lines):

- Waveform: `STEREO_SAMPLE_HEIGHT/L/R_CENTER`; `getSampleDataPeak()` per-channel;
  `drawWaveformChannel()`; stereo draws L/R halves + own center lines.
- `fixStereoSample()` (interleaved forward/pingpong edge taps); `fixSample()` dispatches on flag.
- Copy/duplicate paths use `SAMPLE_LENGTH_{SAMPLES,BYTES}`; overwrite/cut/resize blocked for
  stereo with “Sorry, ...” boxes; new `stereoEditNotSupported()` guard wraps cut/copy/paste/
  trim/fade/volume/etc. (8 call sites).
- `stereoEditNotSupported()` now uses `okBox()` instead of `okBoxThreadSafe()`: every caller
  runs on the main thread, so the thread-safe variant waited for the main loop to pump a
  message box that the main thread itself was blocking on → deadlock.
- New **Loop tempo** tool (`PB_SAMP_EXT_LOOP_STRETCH` → `pbLoopStretchTempo()`):
  resamples whole sample so one loop cycle = N song ticks (1..16, scrollbar+arrows),
  using C4 rate (`getSampleC4Hz`) and `BPM*2/5` tick rate; `loopStretch_Beats`,
  `drawLoopStretchBox()` (current/target ticks), `loopStretchThread()` resampler,
  `pbDoLoopStretch()`, `setupLoopStretchBoxWidgets()` (Apply/Exit + beats controls).
  It also works on **stereo samples**: lengths/loop points stay frame counts, the
  allocation and the resample copy step by 2 for interleaved L/R frames, and the limit is
  `MAX_SAMPLE_LEN/numChannels` frames; the old `stereoEditNotSupported()` gate is gone.
  The beats scrollbar stores `beats*2` (half-tick steps), so `sbSetLoopStretchBeats()`
  divides by 2. `pbLoopStretchTempo()` calls `handleThreadEvents()` in its modal loop so
  the worker thread’s message boxes are serviced.

Supporting: `ft2_trim.c` (`reallocateSmpData` with `SAMPLE_LENGTH_SAMPLES`),
`ft2_sample_ed.h` (`stereoEditNotSupported`, `pbLoopStretchTempo`).

---

## 8. WAV renderer, scopes, misc.

- `ft2_wav_renderer.c`: `vst3SetRenderSoloInstrument(VST3_RENDER_ALL)` at start,
  per-channel `VST3_RENDER_{channelInstr|NONE}` during soloed-track renders,
  reset to ALL at end (VST tails included per rendered channel only).
- `ft2_trim.c`: see §7 (2-line stereo-size fix).
- `ft2_mouse.c` / `ft2_keyboard.c` / `ft2_video.c`: see §5.
- Unchanged behavior verified by diff: `ft2_edit`, `ft2_events`, `ft2_gui`, `ft2_tables`,
  `rtmidi`, `gfxdata`, `helpdata`, most `modloaders/smploaders` beyond
  files listed.

---

## 9. Platform notes and limitations

- VST hosting is **Windows-only** (`_WIN32`/`WIN32`, HWND editors, registry scan,
  `NOMINMAX`). Linux/macOS/CMake and cross builds get the stub: UI entry points still
  exist but scan/assign/process are no-ops and `.xmv` chunks are empty-but-valid.
- New runtime requirements on Windows: 64-bit VST3 bundles / VST2 DLLs, SSE (pre-existing
  check now runs after worker-arg check), SDL2, `third_party/vst3sdk` at build time.
- The bundled help file `src/helpdata/FT2.HLP` still describes the **pre-fork**
  shortcut layout (e.g. `Ctrl+F11` as it behaved upstream); the fork reassigned
  `Ctrl+F11`/`Ctrl+F12` (see section 5). Treat the help text as historical for
  those keys; updating `FT2.HLP` is left to a follow-up.
- Stereo editing is partial by design: cut/resize/overwrite/FX tools refuse stereo
  samples; playback/mixing/display/loading/saving/rendering and the “Loop tempo” stretch
  fully support them.
- Per-instrument insert FX chains stay in memory only (like the master FX chain): they are
  not written to `.xmv` or `FT2.CFG`, so they must be re-created after restarting. They
  apply to the output of the **VST instrument** assigned to an instrument slot, not to
  sample-based instruments (sample playback is mixed globally, not per instrument).
- VST2 plug-ins with more than two pins are accepted, but only the first stereo/mono output
  pair is mixed; extra outputs are discarded.
- Config files remain backward compatible (old sizes still load, cache optional) but new
  files are larger (config + up-to-64 MiB cache); other trackers ignore the `.xmv` tail.

---

## 10. Post-review fixes (2026-12-19)

A code review of this fork produced 17 issues; all of them were fixed in this
pass. Summary of what changed and where:

| # | Issue | Fix |
|---|---|---|
| 1 | `ft2_header.h` only included `ft2_vst3.h` under `_WIN32`, so non-Windows builds call undeclared `vst3*()` (hard error on GCC 14+/Clang 15+) | include is now unconditional |
| 2 | rescanning plugins rebuilt the `plugins` array, leaving `assignedInstrumentPlugins` / effect `pluginIndex` stale (worst case: `.xmv` save writes wrong refs) | scan paths keep a snapshot of the previous list and reindex assignments; consumers read via the new `vst3GetAssignedInstrumentInfo()`; the plugin-list filter is invalidated on rescan (`vstPluginFiltersInvalidate()`) |
| 3 | CMake glob compiled `ft2_vst3_stub.c` on Windows (duplicate symbols vs `ft2_vst3.cpp`) and had no VST3 SDK include path | `CMakeLists.txt` rewritten (see 1.1) |
| 4 | `make-windows.bat`: machine-specific `MINGW_PATH` and SDL paths, `release/win32` output for an x86_64 build, stale v2.28 banner, missing new sources | see 1.2 |
| 5 | no tests | new `tests/test_xmv_chunk.c` (round-trip, truncation, bad magic/version, count cap) and `tests/test_plugin_cache.c` (v1/v2 records, size/count mismatches), built and run by ctest/CI |
| 6 | no CI | new `.github/workflows/ci.yml`: SDL-free test job, `make-linux.sh` build, CMake Linux build, best-effort Windows x64 CMake build |
| 7 | `rebuildVstPluginFilter`/`rebuildVST3PluginFilter` realloc failure left a live pointer marked valid with `pluginCount` entries written past the smaller buffer | on failure the table is dropped (`items=NULL`, `cap=0`) and the unfiltered fallback is used |
| 8 | NaN/Inf from plug-ins passed through clamping (and the build uses `-ffast-math`, which folds `x==x`/`std::isfinite`) | samples are checked by **bit pattern** (`memcpy` to `uint32_t`, exponent mask `0x7F800000`) after `processor->process`, in the scope path, and on effect output; non-finite values are replaced with 0.0f |
| 9 | `.xmv` chunk lost plugin state: writer only emitted live slots, stub wrote count=0, failed assignments were dropped on apply | writer emits live instances **and** carry-over entries for failed/out-of-range instruments; apply retries carry entries; the stub passes the chunk through (see 2.5) |
| 10 | README pointed at `olavrv/ft2-clone` (nonexistent) | link fixed to `8bitbubsy/ft2-clone`; version drift 2.28 (this doc/bat) vs 2.30 (`PROG_VER_STR`, README) is flagged in the header note above |
| 11 | `HOW-TO-COMPILE.txt` had no clone-submodule, CMake, or bat instructions | new "GETTING THE SOURCE" and "BUILDING WITH CMAKE" sections; Windows section now documents Options A/B/C |
| 12 | build outputs committed: `release/macos/**` (82 files), `release/win32/SDL2.dll`, `release/win64/SDL2.dll`, `vs2026_project/x64/Debug/SDL2.dll` | untracked; `.gitignore` got explicit patterns plus negations that keep the vendored `vs2026_project/ft2-clone/sdl` libs, the project-adjacent `SDL2.dll`, and `src/helpdata/ft2hlp_to_h.exe` |
| 13 | orphaned `src/ft2_vst3_stub.cpp` (never compiled) | deleted |
| 14 | CMake 3.7 minimum, no `CONFIGURE_DEPENDS`, `-O3 -ffast-math` in Debug | CMake 3.16, `CONFIGURE_DEPENDS` glob, speed flags gated to non-Debug |
| 15 | `vst3WriteSongVstChunk` holds `lockAudio()` during `captureState()` | documented with an explanatory comment (lock ordering: callback blocked while snapshotting) |
| 16 | `make-macos.sh`: `rm $TARGET_UNIVERAL` typo, codesign used wrong-case `release/macOS/` path, `compile()` reported `rm`'s exit code instead of the compiler's | fixed (script is now also `bash -n` clean) |
| 17 | `FT2.HLP` documents pre-fork `Ctrl+F11`; this doc had machine-local paths and a stale 2.28 baseline | help-file drift noted as a limitation in section 9; machine-local paths removed; baseline/drift note added to the header |

Verification performed for this pass: both unit tests pass under gcc; the whole
`src/` tree passes `gcc -fsyntax-only -Wall -Wextra` against real SDL2 headers;
`src/ft2_vst3.cpp` passes `g++ -fsyntax-only -std=c++17 -Wall -Wextra` against
the real VST3 SDK (`pluginterfaces`) headers; `tests/CMakeLists.txt` configures,
builds, and runs via ctest. A full Windows link and the Linux/macOS app links
are exercised by CI, not locally.

---

## 11. v2.31 release (2026-12-31)

- **Version:** `PROG_VER_STR` is now `"2.31"` (window title, About screen and the
  Windows version resource all use it). New release tag: `v2.31-extended`.
- **Documentation site:** new `docs/` folder with `index.html`, `style.css` and
  `shots/*.png` (19 screenshots): an HTML tour of every tracker screen (pattern and
  extended pattern editor, transpose, advanced edit, instrument and extended
  instrument editor, sample and extended sample editor, trim, WAV renderer, Disk
  Op., the four Config screens, Help, About, Nibbles) plus a short text guide for
  each screen. `docs/capture.py` regenerates all screenshots.
- **Screenshot mode:** `src/ft2_main.c` accepts `--docs-shots=<dir>`. The program
  skips the single-instance check, draws every screen through the normal drawing
  code, saves each screen as a 24-bit BMP, skips config auto-save, and exits before
  the main loop. `docs/capture.py` runs this switch and converts the BMP files to PNG.
- **Changes since the first v2.30-extended release** (all detailed in sections 1-10):
  4-slot per-instrument VST insert FX chains, live search fields in every plug-in
  list, stereo support for the "Loop tempo" tool (and its deadlock fix), multi-output
  VST2 plug-ins backed by scratch buffers, plugin cache and `.xmv` split modules
  (`ft2_plugin_cache.{c,h}`, `ft2_xmv.{c,h}`), SDL-free unit tests, CI workflow and
  the 17 code-review fixes.
- **Windows link fix:** `src/ft2_xmv.h` now wraps its declarations in
  `extern "C"`, so `src/ft2_vst3.cpp` links against the C functions in
  `ft2_xmv.c` (the Windows x64 MinGW build failed with four undefined
  `ft2xmv*` symbols before this fix).
- **README:** updated feature list (per-instrument FX chains, live search, stereo
  loop stretch, docs link).
