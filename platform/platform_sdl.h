// Internal interface between the SDL2 window/event/time platform layer and the
// OpenGL / DirectInput / audio shims.

#ifndef WAZZAL_PLATFORM_SDL_H
#define WAZZAL_PLATFORM_SDL_H

#include "win32_compat.h"

struct SDL_Window;

// Initialize SDL2 video, create the window and OpenGL compatibility context.
bool Platform_InitVideo(int width, int height, bool windowed);
void Platform_ShutdownVideo(void);

// Present the current OpenGL frame and pace the loop when vsync is unavailable.
void Platform_SwapBuffers(void);

// Query the active 4:3 viewport inside the drawable (for glViewport & readback).
void Platform_GetViewport(int* x, int* y, int* w, int* h);
void Platform_GetDrawableSize(int* w, int* h);

// Pump SDL2 events; returns false if the user requested window close / quit.
bool Platform_PollEvents(bool* mouseButton0, bool* mouseButton1);

// Toggle fullscreen/windowed mode (Alt+Enter / F11).
void Platform_SetWindowed(bool windowed);
bool Platform_IsWindowed(void);

// Audio update hook called each frame to advance finished music tracks.
void Platform_PollAudioEvents(void);

#endif // WAZZAL_PLATFORM_SDL_H
