cmake_minimum_required(VERSION 3.16)

project(ft2-clone C CXX)

option(FT2_BUILD_APP "Build the tracker application" ON)
option(FT2_BUILD_TESTS "Build the unit tests" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

if(FT2_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()

if(NOT FT2_BUILD_APP)
	return()
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${ft2-clone_SOURCE_DIR}/release/other/")

# speed-oriented flags for release builds only; Debug stays debuggable (-g, no -O3)
if((CMAKE_CXX_COMPILER_ID MATCHES "Clang") OR (CMAKE_CXX_COMPILER_ID MATCHES "GNU"))
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
		add_compile_options(-g)
	else()
		add_compile_options(-O3)
		add_compile_options(-ffast-math)
	endif()
endif()

file(GLOB ft2-clone_SRC CONFIGURE_DEPENDS
	"${ft2-clone_SOURCE_DIR}/src/rtmidi/*.cpp"
	"${ft2-clone_SOURCE_DIR}/src/*.c"
	"${ft2-clone_SOURCE_DIR}/src/gfxdata/*.c"
	"${ft2-clone_SOURCE_DIR}/src/mixer/*.c"
	"${ft2-clone_SOURCE_DIR}/src/scopes/*.c"
	"${ft2-clone_SOURCE_DIR}/src/modloaders/*.c"
	"${ft2-clone_SOURCE_DIR}/src/smploaders/*.c"
)

if(WIN32)
	# the no-op stub and the real host define the same vst3*() symbols, so the
	# stub must not be compiled into a Windows build (it is in the src/*.c glob)
	list(FILTER ft2-clone_SRC EXCLUDE REGEX "ft2_vst3_stub\\.c$")
	list(APPEND ft2-clone_SRC
		"${ft2-clone_SOURCE_DIR}/src/ft2_vst3.cpp"
		"${ft2-clone_SOURCE_DIR}/src/ft2_vst2.cpp"
	)
else()
	# ft2_vst3_stub.c is already part of the src/*.c glob and provides the
	# whole vst3*() API as no-ops
endif()

add_executable(ft2-clone ${ft2-clone_SRC})

if(WIN32)
	# VST3 SDK headers (the host is written against the SDK's public interfaces)
	target_include_directories(ft2-clone PRIVATE "${ft2-clone_SOURCE_DIR}/third_party/vst3sdk")

	# use the vendored SDL2 that ships with the repository (same copy the
	# Visual Studio project uses), so a fresh clone builds without extra deps
	target_include_directories(ft2-clone SYSTEM PRIVATE
		"${ft2-clone_SOURCE_DIR}/vs2026_project/ft2-clone/sdl/include")
	if(CMAKE_SIZEOF_VOID_P EQUAL 8)
		set(FT2_SDL_LIB_DIR "${ft2-clone_SOURCE_DIR}/vs2026_project/ft2-clone/sdl/lib64")
	else()
		set(FT2_SDL_LIB_DIR "${ft2-clone_SOURCE_DIR}/vs2026_project/ft2-clone/sdl/lib")
	endif()
	target_link_directories(ft2-clone PRIVATE "${FT2_SDL_LIB_DIR}")
	target_link_libraries(ft2-clone PRIVATE SDL2main SDL2 shlwapi winmm imm32 version setupapi ole32 oleaut32)
	target_compile_definitions(ft2-clone PRIVATE WIN32 _CRT_SECURE_NO_WARNINGS NOMINMAX HAS_MIDI __WINDOWS_MM__)
	# match the Visual Studio project: GUI subsystem, entry via SDL2main
	set_target_properties(ft2-clone PROPERTIES WIN32_EXECUTABLE TRUE)
else()
	# Find SDL2 without assuming one specific packaging:
	#  1. imported targets from SDL2Config.cmake (most distros/Homebrew),
	#  2. the classic FindSDL2 module variables,
	#  3. pkg-config (sdl2).
	find_package(SDL2 QUIET)
	if(TARGET SDL2::SDL2)
		target_link_libraries(ft2-clone PRIVATE SDL2::SDL2)
	elseif(SDL2_FOUND AND SDL2_LIBRARIES)
		if(SDL2_INCLUDE_DIRS)
			target_include_directories(ft2-clone SYSTEM PRIVATE ${SDL2_INCLUDE_DIRS})
		endif()
		target_link_libraries(ft2-clone PRIVATE ${SDL2_LIBRARIES})
	else()
		find_package(PkgConfig REQUIRED)
		pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
		target_link_libraries(ft2-clone PRIVATE PkgConfig::SDL2)
	endif()
	target_link_libraries(ft2-clone PRIVATE m)
	target_compile_definitions(ft2-clone PRIVATE HAS_MIDI)
endif()

find_package(Threads REQUIRED)
target_link_libraries(ft2-clone PRIVATE Threads::Threads)

if(UNIX)
	if(APPLE)
		find_library(COREAUDIO CoreAudio REQUIRED)
		find_library(COREFOUNDATION CoreFoundation REQUIRED)
		find_library(COREMIDI CoreMIDI REQUIRED)
		find_library(ICONV iconv REQUIRED)
		target_link_libraries(ft2-clone PRIVATE ${COREAUDIO} ${COREMIDI} ${COREFOUNDATION} ${ICONV})
		target_compile_definitions(ft2-clone PRIVATE __MACOSX_CORE__)
	else()
		# musl systems need musl-fts installed, others have it with glibc
		find_library(FTS fts)
		if(FTS)
			target_link_libraries(ft2-clone PRIVATE fts)
		endif()
		target_link_libraries(ft2-clone PRIVATE asound)
		target_compile_definitions(ft2-clone PRIVATE __LINUX_ALSA__)
	endif()
endif()

install(TARGETS ft2-clone RUNTIME DESTINATION bin)
