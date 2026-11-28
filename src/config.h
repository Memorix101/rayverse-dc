#ifndef CONFIG_H
#define CONFIG_H

// Remove the 4-pixel-wide black bar on the left of the screen.
#define FIX_BLACK_BAR_ON_THE_LEFT

// Fix boss health bar rendering bug with Mr Stone and Mr Skops (yellow is visible behind transparent part of the boss portrait)
#define FIX_BOSS_HEALTH_BAR_DRAWING_BUG

// Combine camera parallax and automatic drift before rounding to a pixel (this prevents background jitter).
// Comment out to use the original DOS rounding for scrolling background bands.
#define FIX_BACKGROUND_SCROLL_JITTER

// Set to 1 to exercise the DOS level-music timer and drive restart sequence
// using the numbered OGG tracks. By default the mixer loops them at EOF.
#define USE_DOS_CD_LOOP_TIMING 0

// Opt in to diagnostics for legacy DOS hardware calls bypassed by the port.
//#define NOTIFY_UNIMPLEMENTED_DOS_FUNCS

// Older graphics cards might only work if the texture size is a power of two.
// This could be relevant if you want to get Rayverse to work on Win9x on period-correct hardware.
// If set, will use power-of-two sized textures (only applies to Windows in OpenGL 1.1/non-ImGui enabled mode)
#define USE_POWER_OF_2_TEXTURES_ON_WINDOWS 0

// NOTE: To compile with the Dear ImGui debug layout enabled/disabled, pass -DWITH_IMGUI=1 or -DWITH_IMGUI=0 to CMake.
// This will add the ImGui-specific source files and also set the WITH_IMGUI macro to 1 or 0.


// Define compile-time guards to deal with differences across versions.
// These are currently purely for documentation purposes! However, they might help in merging the codebases in the future.
#define PC
//#define PS1

#endif //CONFIG_H
