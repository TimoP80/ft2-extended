// for finding memory leaks in debug mode with Visual Studio
#if defined _DEBUG && defined _MSC_VER
#include <crtdbg.h>
#endif

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h> // modf()
#include <sys/stat.h> // mkdir()
#ifdef _WIN32
#define WIN32_MEAN_AND_LEAN
#include <windows.h>
#include <SDL2/SDL_syswm.h>
#else
#include <unistd.h> // chdir()
#endif
#include "ft2_header.h"
#include "ft2_gui.h"
#include "ft2_video.h"
#include "ft2_audio.h"
#include "ft2_mouse.h"
#include "ft2_keyboard.h"
#include "ft2_config.h"
#include "ft2_sample_ed.h"
#include "ft2_diskop.h"
#include "scopes/ft2_scopes.h"
#include "scopes/ft2_scopedraw.h"
#include "ft2_about.h"
#include "ft2_pattern_ed.h"
#include "ft2_module_loader.h"
#include "ft2_sampling.h"
#include "ft2_audioselector.h"
#include "ft2_help.h"
#include "ft2_midi.h"
#include "ft2_events.h"
#include "ft2_bmp.h"
#include "ft2_structs.h"
#include "ft2_hpc.h"
#include "ft2_smpfx.h"
#include "ft2_vst3.h"
#include "mixer/ft2_windowed_sinc.h"
#include "ft2_inst_ed.h"
#include "ft2_nibbles.h"
#include "ft2_trim.h"
#include "ft2_wav_renderer.h"

static void initializeVars(void);
static void cleanUpAndExit(void); // never call this inside the main loop
static void takeDocsScreenshots(void);

// documentation screenshot mode (--docs-shots=<dir>)
static bool docsShotsMode;
static const char *docsShotsDir;

static void docsPutU16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void docsPutU32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

static bool docsSaveBMP(const char *name)
{
	const int32_t w = SCREEN_W;
	const int32_t h = SCREEN_H;
	const int32_t rowSize = (w * 3 + 3) & ~3;

	char path[PATH_MAX + 64];
	snprintf(path, sizeof path, "%s/%s.bmp", docsShotsDir, name);

	FILE *f = fopen(path, "wb");
	if (f == NULL)
	{
		fprintf(stderr, "docs: couldn't create %s\n", path);
		return false;
	}

	uint8_t hdr[54];
	memset(hdr, 0, sizeof hdr);
	hdr[0] = 'B';
	hdr[1] = 'M';
	docsPutU32(&hdr[2], 54 + (uint32_t)(rowSize * h));
	docsPutU32(&hdr[10], 54);
	docsPutU32(&hdr[14], 40);
	docsPutU32(&hdr[18], (uint32_t)w);
	docsPutU32(&hdr[22], (uint32_t)h);
	docsPutU16(&hdr[26], 1);
	docsPutU16(&hdr[28], 24);
	docsPutU32(&hdr[34], (uint32_t)(rowSize * h));
	docsPutU32(&hdr[38], 2835);
	docsPutU32(&hdr[42], 2835);
	fwrite(hdr, 1, sizeof hdr, f);

	uint8_t *row = (uint8_t *)malloc(rowSize);
	if (row == NULL)
	{
		fclose(f);
		return false;
	}

	for (int32_t y = h - 1; y >= 0; y--)
	{
		const uint32_t *src = &video.frameBuffer[y * SCREEN_W];
		uint8_t *dst = row;

		for (int32_t x = 0; x < w; x++)
		{
			const uint32_t px = src[x];
			dst[0] = (uint8_t)px;
			dst[1] = (uint8_t)(px >> 8);
			dst[2] = (uint8_t)(px >> 16);
			dst += 3;
		}

		fwrite(row, 1, rowSize, f);
	}

	free(row);
	fclose(f);
	printf("docs: wrote %s\n", path);
	return true;
}

static void docsShot(const char *name)
{
	handleRedrawing();
	docsSaveBMP(name);
}

static void docsShowMainScreen(void)
{
	if (ui.extendedPatternEditor)
		exitPatternEditorExtended();

	ui.aboutScreenShown = false;
	ui.configScreenShown = false;
	ui.helpScreenShown = false;
	ui.nibblesShown = false;

	showTopScreen(false);
	showPatternEditor();
}

// every screen is drawn on top of a fresh main screen, so nothing is left over
static void docsCapture(const char *name, void (*showFunc)(void))
{
	docsShowMainScreen();
	if (showFunc != NULL)
		showFunc();
	docsShot(name);
}

static void takeDocsScreenshots(void)
{
	// make the output path absolute (Disk Op. and file dialogs change the CWD)
	char absDir[PATH_MAX + 1];
#ifdef _WIN32
	if (GetFullPathNameA(docsShotsDir, PATH_MAX + 1, absDir, NULL) > 0)
		docsShotsDir = absDir;
#else
	{
		char *rp = realpath(docsShotsDir, absDir);
		if (rp != NULL)
			docsShotsDir = absDir;
	}
#endif

#ifdef _WIN32
	CreateDirectoryA(docsShotsDir, NULL);
#else
	mkdir(docsShotsDir, 0755);
#endif

	docsCapture("pattern-editor", NULL);
	docsCapture("pattern-editor-extended", patternEditorExtended);
	docsCapture("instrument-editor", showInstEditor);
	docsCapture("instrument-editor-ext", showInstEditorExt);
	docsCapture("sample-editor", showSampleEditor);
	docsCapture("sample-editor-ext", showSampleEditorExt);
	docsCapture("disk-op", showDiskOpScreen);
	docsCapture("zap-trim", showTrimScreen);
	docsCapture("wav-renderer", showWavRenderer);
	docsCapture("advanced-edit", showAdvEdit);
	docsCapture("transpose", showTranspose);

	editor.currConfigScreen = CONFIG_SCREEN_AUDIO;
	docsCapture("config-audio", showConfigScreen);

	editor.currConfigScreen = CONFIG_SCREEN_LAYOUT;
	docsCapture("config-layout", showConfigScreen);

	editor.currConfigScreen = CONFIG_SCREEN_MISCELLANEOUS;
	docsCapture("config-misc", showConfigScreen);

	editor.currConfigScreen = CONFIG_SCREEN_VST3;
	docsCapture("config-vst3", showConfigScreen);

#ifdef HAS_MIDI
	editor.currConfigScreen = CONFIG_SCREEN_MIDI_INPUT;
	docsCapture("config-midi", showConfigScreen);
#endif

	docsCapture("help", showHelpScreen);
	docsCapture("about", showAboutScreen);
	docsCapture("nibbles", showNibblesScreen);
}

#ifdef __APPLE__
static void osxSetDirToProgramDirFromArgs(char **argv);
#endif

#ifdef _WIN32
static void disableWasapi(void);
#endif

int main(int argc, char *argv[])
{
	for (int32_t i = 1; i < argc; i++)
	{
		if (argv[i] != NULL && strncmp(argv[i], "--docs-shots=", 13) == 0)
		{
			docsShotsMode = true;
			docsShotsDir = argv[i] + 13;
		}
	}

#ifdef _WIN32
	// Isolated VST3 scanner worker. This must be handled before SDL, config, window and
	// single-instance setup so the worker doesn't touch the user's files or running instance.
	if (argc >= 2 && argv[1] != NULL && strcmp(argv[1], "--ft2-vst3-scan-worker") == 0)
	{
		vst3ScannerWorkerMain();
		return 0;
	}

	// test for SSE/SSE2 presence very first, to make sure no SSE/SSE2 code is attempted to be ran
	if (!SDL_HasSSE())
	{
		MessageBoxA(NULL, "Your computer's processor doesn't have the SSE instruction set " \
			"which is needed for this program to run. Sorry!", "Error", MB_ICONEXCLAMATION);
		return 0;
	}

	if (!SDL_HasSSE2())
	{
		MessageBoxA(NULL, "Your computer's processor doesn't have the SSE2 instruction set " \
			"which is needed for this program to run. Sorry!", "Error", MB_ICONEXCLAMATION);
		return 0;
	}
#endif

#if defined _WIN32 || defined __APPLE__
	SDL_version sdlVer;
#endif

	// for finding memory leaks in debug mode with Visual Studio
#if defined _DEBUG && defined _MSC_VER
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

#if SDL_MAJOR_VERSION == 2 && SDL_MINOR_VERSION == 0 && SDL_PATCHLEVEL < 5
#pragma message("WARNING: The SDL2 dev lib is older than ver 2.0.5. You'll get fullscreen mode issues and no audio input sampling.")
#pragma message("At least version 2.0.7 is recommended.")
#endif

	SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH);
	SDL_EnableScreenSaver(); // allow screensaver to activate

	initializeVars();
	setupCrashHandler();

	// on Windows and macOS, test what version SDL2.DLL is (against library version used in compilation)
#if defined _WIN32 || defined __APPLE__
	SDL_GetVersion(&sdlVer);
	if (sdlVer.major != SDL_MAJOR_VERSION || sdlVer.minor != SDL_MINOR_VERSION || sdlVer.patch != SDL_PATCHLEVEL)
	{
#ifdef _WIN32
		showErrorMsgBox("SDL2.dll is not the expected version, the program will terminate.\n\n" \
		                "Loaded dll version: %d.%d.%d\n" \
		                "Required (compiled with) version: %d.%d.%d\n\n",
		                sdlVer.major, sdlVer.minor, sdlVer.patch,
		                SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);
#else
		showErrorMsgBox("The loaded SDL2 library is not the expected version, the program will terminate.\n\n" \
		                "Loaded library version: %d.%d.%d\n" \
		                "Required (compiled with) version: %d.%d.%d",
		                sdlVer.major, sdlVer.minor, sdlVer.patch,
		                SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);
#endif
		return 0;
	}
#endif

	hpc_Init();

	// ALT+F4 is used in FT2, but is "close program" in some cases...
#if SDL_MINOR_VERSION >= 24 || (SDL_MINOR_VERSION == 0 && SDL_PATCHLEVEL >= 4)
	SDL_SetHint("SDL_WINDOWS_NO_CLOSE_ON_ALT_F4", "1");
#endif

#ifdef _WIN32
#ifndef _MSC_VER
	SetProcessDPIAware();
#endif

	disableWasapi(); // disable problematic WASAPI SDL2 audio driver on Windows (causes clicks/pops sometimes...)
	                 // 13.03.2020: This is still needed with SDL 2.0.12...
#endif

	/* SDL 2.0.9 for Windows has a serious bug where you need to initialize the joystick subsystem
	** (even if you don't use it) or else weird things happen like random stutters, keyboard (rarely) being
	** reinitialized in Windows and what not.
	** Ref.: https://bugzilla.libsdl.org/show_bug.cgi?id=4391
	*/
#if defined _WIN32 && SDL_MAJOR_VERSION == 2 && SDL_MINOR_VERSION == 0 && SDL_PATCHLEVEL == 9
	if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0)
#else
	if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO) != 0)
#endif
	{
		showErrorMsgBox("Couldn't initialize SDL:\n%s", SDL_GetError());
		return 1;
	}

	SDL_SetHint("SDL_MOUSE_FOCUS_CLICKTHROUGH", "1");
	SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

	/* Text input is started by default in SDL2, turn it off to remove ~2ms spikes per key press.
	** We manuallay start it again when a text edit box is activated, and stop it when done.
	** Ref.: https://bugzilla.libsdl.org/show_bug.cgi?id=4166
	*/
	SDL_StopTextInput();

	hpc_SetDurationInHz(&video.vblankHpc, VBLANK_HZ);

#ifdef __APPLE__
	osxSetDirToProgramDirFromArgs(argv);
#endif
	if (!setupExecutablePath() || !loadBMPs() || !setupWindowedSincTables())
	{
		cleanUpAndExit();
		return 1;
	}

	loadConfigOrSetDefaults(); // config must be loaded at this exact point

	if (!setupWindow() || !setupRenderer())
	{
		// error message was shown in the functions above
		cleanUpAndExit();
		return 1;
	}

#ifdef _WIN32
	// allow only one instance, and send arguments to it (what song to play)
	if (!docsShotsMode && handleSingleInstancing(argc, argv))
	{
		cleanUpAndExit();
		return 0; // close current instance, the main instance got a message now
	}
#endif

	if (!setupDiskOp())
	{
		cleanUpAndExit();
		return 1;
	}

	audio.currOutputDevice = getAudioOutputDeviceFromConfig();
	audio.currInputDevice = getAudioInputDeviceFromConfig();

	if (!setupAudio(CONFIG_HIDE_ERRORS)) // can we open the audio device?
	{
		// nope, try with the default audio device
		setToDefaultAudioOutputDevice();

		if (!setupAudio(CONFIG_HIDE_ERRORS)) // does it work this time?
		{
			// nope, try safe values (44.1kHz 16-bit @ 1024 samples)
			config.audioFreq = 44100;
			config.specialFlags &= ~(BITDEPTH_32 + BUFFSIZE_512 + BUFFSIZE_2048);
			config.specialFlags |=  (BITDEPTH_16 + BUFFSIZE_1024);

			if (!setupAudio(CONFIG_SHOW_ERRORS)) // this time it surely must work?!
			{
				cleanUpAndExit(); // well, nope!
				return 1;
			}
		}
	}

	if (!setupReplayer() || !setupGUI() || !initScopes())
	{
		cleanUpAndExit();
		return 1;
	}

	pauseAudio();
	resumeAudio();
	rescanAudioDevices();

#ifdef _WIN32 // on Windows we show the window at this point
	SDL_ShowWindow(video.window);
#endif

	if (config.windowFlags & START_IN_FULLSCR)
	{
		video.fullscreen = true;
		enterFullscreen();
	}

#ifdef HAS_MIDI
	// MIDI init can take several seconds, use thread
	midi.initMidiThread = SDL_CreateThread(initMidiFunc, "MIDI init thread", NULL);
	if (midi.initMidiThread == NULL)
	{
		showErrorMsgBox("Couldn't create MIDI initialization thread!");
		cleanUpAndExit();
		return 1;
	}
#endif

	hpc_ResetCounters(&video.vblankHpc); // quirk: this is needed for potential okBox() calls in handleModuleLoadFromArg()
	handleModuleLoadFromArg(argc, argv);

	if (docsShotsMode)
	{
		takeDocsScreenshots();
		editor.programRunning = false; // don't enter the main loop
	}

	editor.mainLoopOngoing = true;
	hpc_ResetCounters(&video.vblankHpc); // this must be the last thing we do before entering the main loop

	while (editor.programRunning)
	{
		beginFPSCounter();
		handleThreadEvents();
		readInput();
		handleEvents();
		handleRedrawing();
		flipFrame();
		endFPSCounter();
	}

	if (config.cfg_AutoSave && !docsShotsMode)
		saveConfig(CONFIG_HIDE_ERRORS);

	cleanUpAndExit();
	return 0;
}

static void initializeVars(void)
{
	srand((uint32_t)time(NULL));

	// clear common structs
#ifdef HAS_MIDI
	memset(&midi, 0, sizeof (midi));
#endif
	memset(&video, 0, sizeof (video));
	memset(&keyb, 0, sizeof (keyb));
	memset(&mouse, 0, sizeof (mouse));
	memset(&editor, 0, sizeof (editor));
	memset((void *)&pattMark, 0, sizeof (pattMark));
	memset(&pattSync, 0, sizeof (pattSync));
	memset(&chSync, 0, sizeof (chSync));
	memset(&song, 0, sizeof (song));

	calcMiscReplayerVars();

	// used for scopes and sampling position line (sampler screen)
	for (int32_t i = 0; i < MAX_CHANNELS; i++)
	{
		lastChInstr[i].instrNum = 255;
		lastChInstr[i].smpNum = 255;
	}

	// now set data that must be initialized to non-zero values...

	audio.locked = true; // XXX: Why..?
	audio.rescanAudioDevicesSupported = true;

	// set non-zero values

	editor.moduleSaveMode = MOD_SAVE_MODE_XM;
	editor.sampleSaveMode = SMP_SAVE_MODE_WAV;

	ui.sampleDataOrLoopDrag = -1;

	mouse.lastUsedObjectID = OBJECT_ID_NONE;

	editor.editRowSkip = 1;
	editor.srcInstr = 1;
	editor.curInstr = 1;
	editor.curOctave = 4;
	editor.smpEd_NoteNr = 1+NOTE_C4;

	editor.ptnJumpPos[0] = 0x00;
	editor.ptnJumpPos[1] = 0x10;
	editor.ptnJumpPos[2] = 0x20;
	editor.ptnJumpPos[3] = 0x30;

	editor.copyMaskEnable = true;
	memset(editor.copyMask, 1, sizeof (editor.copyMask));
	memset(editor.pasteMask, 1, sizeof (editor.pasteMask));

	editor.diskOpReadOnOpen = true;

	audio.linearPeriodsFlag = true;

#ifdef HAS_MIDI
	midi.enable = true;
#endif

	editor.programRunning = true;
}

static void cleanUpAndExit(void) // never call this inside the main loop!
{
#ifdef HAS_MIDI
	// we used a thread to init MIDI (as it could take several seconds)
	if (midi.initMidiThread != NULL)
	{
		SDL_WaitThread(midi.initMidiThread, NULL);
		midi.initMidiThread = NULL;
	}

	midi.enable = false; // stop MIDI callback from doing things
	while (midi.callbackBusy) SDL_Delay(10); // wait for MIDI callback to finish

	closeMidiInDevice();
	freeMidiIn();
	freeMidiInputDeviceList();

	if (midi.inputDeviceName != NULL)
	{
		free(midi.inputDeviceName);
		midi.inputDeviceName = NULL;
	}

	if (editor.midiConfigFileLocationU != NULL)
	{
		free(editor.midiConfigFileLocationU);
		editor.midiConfigFileLocationU = NULL;
	}
#endif

	// unload the plug-ins while their editor windows and the message loop are
	// still alive, and before the main window they are parented to goes away
	vst3Cleanup();

	closeAudio();
	closeReplayer();
	closeVideo();
	freeSprites();
	freeDiskOp();
	clearCopyBuffer();
	clearSampleUndo();
	freeAudioDeviceSelectorBuffers();
	windUpFTHelp();
	freeTextBoxes();
	freeMouseCursors();
	freeBMPs();

	if (editor.audioDevConfigFileLocationU != NULL)
	{
		free(editor.audioDevConfigFileLocationU);
		editor.audioDevConfigFileLocationU = NULL;
	}

	if (editor.configFileLocationU != NULL)
	{
		free(editor.configFileLocationU);
		editor.configFileLocationU = NULL;
	}

	if (editor.binaryPathU != NULL)
	{
		free(editor.binaryPathU);
		editor.binaryPathU = NULL;
	}

#ifdef _WIN32
	closeSingleInstancing();
#endif

	SDL_Quit();
}

#ifdef __APPLE__
static void osxSetDirToProgramDirFromArgs(char **argv)
{
	/* OS X/macOS: hackish way of setting the current working directory to the place where we double clicked
	** on the icon (for FT2.CFG loading)
	*/

	// if we launched from the terminal, argv[0][0] would be '.'
	if (argv[0] != NULL && argv[0][0] == DIR_DELIMITER) // don't do the hack if we launched from the terminal
	{
		char *tmpPath = strdup(argv[0]);
		if (tmpPath != NULL)
		{
			// cut off program filename
			int32_t tmpPathLen = strlen(tmpPath);
			for (int32_t i = tmpPathLen - 1; i >= 0; i--)
			{
				if (tmpPath[i] == DIR_DELIMITER)
				{
					tmpPath[i] = '\0';
					break;
				}
			}

			chdir(tmpPath); // path to binary
			chdir("../../../"); // we should now be in the directory where the config can be

			free(tmpPath);
		}
	}
}
#endif

#ifdef _WIN32
static void disableWasapi(void)
{
	// disable problematic WASAPI SDL2 audio driver on Windows (causes clicks/pops sometimes...)

	const int32_t numAudioDrivers = SDL_GetNumAudioDrivers();
	if (numAudioDrivers <= 1)
		return;

	// look for directsound and enable it if found
	for (int32_t i = 0; i < numAudioDrivers; i++)
	{
		const char *audioDriver = SDL_GetAudioDriver(i);
		if (audioDriver != NULL && strcmp("directsound", audioDriver) == 0)
		{
			SDL_setenv("SDL_AUDIODRIVER", "directsound", true);
			audio.rescanAudioDevicesSupported = false;
			return;
		}
	}

	// directsound is not available, try winmm
	for (int32_t i = 0; i < numAudioDrivers; i++)
	{
		const char *audioDriver = SDL_GetAudioDriver(i);
		if (audioDriver != NULL && strcmp("winmm", audioDriver) == 0)
		{
			SDL_setenv("SDL_AUDIODRIVER", "winmm", true);
			audio.rescanAudioDevicesSupported = false;
			return;
		}
	}

	// we didn't find directsound or winmm, let's use wasapi after all...
}
#endif
