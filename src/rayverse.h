#ifndef RAYVERSE_H
#define RAYVERSE_H

// Configuration macros for Rayverse
#include "config.h"

#ifndef WITH_IMGUI
#define WITH_IMGUI 0
#endif

// Some workarounds to deal with MSVC-specific stuff
#ifdef _MSC_VER
#if _MSC_VER < 1900
#define snprintf _snprintf
#define for if(0); else for // prevent error C2374: multiple initialization in for loops
#endif
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#endif

#ifdef _WIN32
// Headers specific to Windows
#include <malloc.h>
#include <windows.h>
#include <mmsystem.h> // needed for dsound.h
#include <dsound.h>   // needed for IDirectSound and IDirectSoundBuffer in types.h
#include <GL/gl.h>
#include <GL/glu.h>
#elif defined(_arch_dreamcast)
// Headers specific to the Sega Dreamcast (KallistiOS)
#include <kos.h>
#include <dc/sound/stream.h>
#include <alloca.h>
// Music backend on the Dreamcast: 0 = stream the .ogg files from the data track through
// kos-ports' Tremor decoder (thread-based, integer math), 1 = Red Book CDDA played by the
// GD-ROM drive (needs the audio tracks on the disc, see tools/make_cdi.sh MUSIC=cdda).
#ifndef DC_MUSIC_CDDA
#define DC_MUSIC_CDDA 0
#endif
#if !DC_MUSIC_CDDA
// Integer Vorbis decoder from kos-ports; libtremor doesn't install into the shared
// kos-ports include dir, so the Makefile adds $(KOS_PORTS)/libtremor/inst/include.
#include <sndoggvorbis.h>
#endif
#else
// Headers specific to Linux / macOS
#include <SDL.h>
#include <SDL_syswm.h>
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION // silence OpenGL deprecation warning on macOS
#include <OpenGL/gl3.h>
#else
#include <GL/glew.h>
#endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <math.h>
#include <time.h>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c" // needed for ogg_t in types.h

#include "common.h" // basic macros and types
#include "types.h"  // Rayverse type definitions
#include "proto.h"  // Rayverse function prototypes
#include "data.c"   // Rayverse global variables

#endif //RAYVERSE_H
