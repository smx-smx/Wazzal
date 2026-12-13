// SDL2 windowing, event pump, timing, and POSIX/Win32 helper implementations.

#include "platform_sdl.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

const GUID GUID_NULL = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };

static SDL_Window*   g_window       = NULL;
static SDL_GLContext g_glContext    = NULL;
static bool          g_windowed     = false;
static int           g_cursorCount  = 0;
static uint64_t      g_lastSwapPerf = 0;
static struct timespec g_startTime  = { 0, 0 };
static bool          g_startTimeSet = false;

// ---------------------------------------------------------------------------
// Win32 / MSVC helper replacements
// ---------------------------------------------------------------------------

static char* IntToStr(long long value, char* str, int base) {
    if (!str) return NULL;
    if (base < 2 || base > 36) {
        str[0] = '\0';
        return str;
    }
    char* p = str;
    bool neg = false;
    unsigned long long uval;
    if (value < 0 && base == 10) {
        neg = true;
        uval = (unsigned long long)(-(value + 1)) + 1ULL;
    } else {
        uval = (unsigned long long)value;
    }
    do {
        unsigned int rem = (unsigned int)(uval % (unsigned long long)base);
        *p++ = (char)(rem < 10 ? ('0' + rem) : ('a' + rem - 10));
        uval /= (unsigned long long)base;
    } while (uval > 0);
    if (neg) *p++ = '-';
    *p = '\0';

    for (char* l = str, *r = p - 1; l < r; ++l, --r) {
        char tmp = *l;
        *l = *r;
        *r = tmp;
    }
    return str;
}

char* itoa(int value, char* str, int base) {
    return IntToStr((long long)value, str, base);
}

char* ltoa(long value, char* str, int base) {
    return IntToStr((long long)value, str, base);
}

DWORD GetTickCount(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (!g_startTimeSet) {
        g_startTime = now;
        g_startTimeSet = true;
    }
    int64_t sec = (int64_t)(now.tv_sec - g_startTime.tv_sec);
    int64_t nsec = (int64_t)(now.tv_nsec - g_startTime.tv_nsec);
    int64_t ms = sec * 1000 + nsec / 1000000;
    if (ms < 0) ms = 0;
    return (DWORD)ms;
}

void GetLocalTime(SYSTEMTIME* lpSystemTime) {
    if (!lpSystemTime) return;
    memset(lpSystemTime, 0, sizeof(*lpSystemTime));
    time_t now = time(NULL);
    struct tm tmLocal;
    localtime_r(&now, &tmLocal);
    lpSystemTime->wYear      = (WORD)(tmLocal.tm_year + 1900);
    lpSystemTime->wMonth     = (WORD)(tmLocal.tm_mon + 1);
    lpSystemTime->wDayOfWeek = (WORD)tmLocal.tm_wday;
    lpSystemTime->wDay       = (WORD)tmLocal.tm_mday;
    lpSystemTime->wHour      = (WORD)tmLocal.tm_hour;
    lpSystemTime->wMinute    = (WORD)tmLocal.tm_min;
    lpSystemTime->wSecond    = (WORD)tmLocal.tm_sec;
}

DWORD GetModuleFileName(HINSTANCE hModule, LPSTR lpFilename, DWORD nSize) {
    (void)hModule;
    if (lpFilename && nSize > 0) lpFilename[0] = '\0';
    return 0;
}

HANDLE FindFirstFile(LPCSTR lpFileName, WIN32_FIND_DATA* lpFindFileData) {
    if (!lpFileName) return INVALID_HANDLE_VALUE;
    if (access(lpFileName, F_OK) == 0) {
        if (lpFindFileData) {
            memset(lpFindFileData, 0, sizeof(*lpFindFileData));
            strncpy(lpFindFileData->cFileName, lpFileName, MAX_PATH - 1);
        }
        return (HANDLE)(intptr_t)1;
    }
    return INVALID_HANDLE_VALUE;
}

BOOL FindClose(HANDLE hFindFile) {
    (void)hFindFile;
    return TRUE;
}

BOOL GetCursorPos(POINT* lpPoint) {
    if (!lpPoint) return FALSE;
    int mx = 0, my = 0;
    SDL_GetMouseState(&mx, &my);

    if (g_window) {
        int ww = 0, wh = 0, dw = 0, dh = 0;
        SDL_GetWindowSize(g_window, &ww, &wh);
        SDL_GL_GetDrawableSize(g_window, &dw, &dh);
        if (ww > 0 && wh > 0 && dw > 0 && dh > 0) {
            float dx = (float)mx * ((float)dw / (float)ww);
            float dy = (float)my * ((float)dh / (float)wh);

            int vx, vy, vw, vh;
            Platform_GetViewport(&vx, &vy, &vw, &vh);
            // Viewport y is OpenGL bottom-up; convert to top-down window coords.
            int vyTop = dh - (vy + vh);
            if (vw > 0 && vh > 0) {
                float lx = (dx - (float)vx) * (1024.0f / (float)vw);
                float ly = (dy - (float)vyTop) * (768.0f / (float)vh);
                if (lx < 0.0f) lx = 0.0f;
                if (lx > 1023.0f) lx = 1023.0f;
                if (ly < 0.0f) ly = 0.0f;
                if (ly > 767.0f) ly = 767.0f;
                lpPoint->x = (LONG)lx;
                lpPoint->y = (LONG)ly;
                return TRUE;
            }
        }
    }

    lpPoint->x = (LONG)mx;
    lpPoint->y = (LONG)my;
    return TRUE;
}

BOOL ScreenToClient(HWND hWnd, POINT* lpPoint) {
    (void)hWnd; (void)lpPoint;
    return TRUE;
}

int ShowCursor(BOOL bShow) {
    if (bShow) g_cursorCount++;
    else       g_cursorCount--;
    SDL_ShowCursor(g_cursorCount >= 0 ? SDL_ENABLE : SDL_DISABLE);
    return g_cursorCount;
}

HCURSOR SetCursor(HCURSOR hCursor) {
    (void)hCursor;
    return NULL;
}

HCURSOR LoadCursor(HINSTANCE hInstance, LPCSTR lpCursorName) {
    (void)hInstance; (void)lpCursorName;
    return NULL;
}

// ---------------------------------------------------------------------------
// SDL2 Video & Event Management
// ---------------------------------------------------------------------------

bool Platform_InitVideo(int width, int height, bool windowed) {
    if (!(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO)) {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
            fprintf(stderr, "Wazzal: SDL_InitSubSystem(VIDEO) failed: %s\n", SDL_GetError());
            return false;
        }
    }

    g_windowed = windowed;

    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (windowed) {
        flags |= SDL_WINDOW_RESIZABLE;
    } else {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    g_window = SDL_CreateWindow("Wazzal",
                                SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                width, height, flags);
    if (!g_window) {
        fprintf(stderr, "Wazzal: SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    g_glContext = SDL_GL_CreateContext(g_window);
    if (!g_glContext) {
        // Retry without explicit compatibility profile attribute.
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        g_glContext = SDL_GL_CreateContext(g_window);
    }
    if (!g_glContext) {
        fprintf(stderr, "Wazzal: SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_window);
        g_window = NULL;
        return false;
    }

    SDL_GL_MakeCurrent(g_window, g_glContext);
    if (SDL_GL_SetSwapInterval(1) != 0) {
        SDL_GL_SetSwapInterval(0);
    }

    g_lastSwapPerf = SDL_GetPerformanceCounter();
    return true;
}

void Platform_ShutdownVideo(void) {
    if (g_glContext) {
        SDL_GL_DeleteContext(g_glContext);
        g_glContext = NULL;
    }
    if (g_window) {
        SDL_DestroyWindow(g_window);
        g_window = NULL;
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void Platform_GetDrawableSize(int* w, int* h) {
    if (g_window) {
        SDL_GL_GetDrawableSize(g_window, w, h);
    } else {
        *w = 1024;
        *h = 768;
    }
}

void Platform_GetViewport(int* x, int* y, int* w, int* h) {
    int dw = 1024, dh = 768;
    Platform_GetDrawableSize(&dw, &dh);
    if (dw <= 0) dw = 1024;
    if (dh <= 0) dh = 768;

    // Preserve the game's 4:3 aspect ratio inside any window or desktop resolution.
    int vw = dw;
    int vh = (dw * 3) / 4;
    if (vh > dh) {
        vh = dh;
        vw = (dh * 4) / 3;
    }
    *w = vw;
    *h = vh;
    *x = (dw - vw) / 2;
    *y = (dh - vh) / 2;
}

void Platform_SwapBuffers(void) {
    if (g_window) {
        SDL_GL_SwapWindow(g_window);
    }

    // Pace frames to at least ~5 ms so GetTickCount() delta is never stuck at 0
    // on displays without vsync (e.g., Xvfb or uncapped GPUs).
    uint64_t freq = SDL_GetPerformanceFrequency();
    uint64_t now = SDL_GetPerformanceCounter();
    if (freq > 0 && g_lastSwapPerf > 0) {
        double elapsedMs = (double)(now - g_lastSwapPerf) * 1000.0 / (double)freq;
        if (elapsedMs < 5.0) {
            Uint32 delayMs = (Uint32)(5.0 - elapsedMs);
            if (delayMs > 0) SDL_Delay(delayMs);
            now = SDL_GetPerformanceCounter();
        }
    }
    g_lastSwapPerf = now;
}

void Platform_SetWindowed(bool windowed) {
    g_windowed = windowed;
    if (!g_window) return;
    if (windowed) {
        SDL_SetWindowFullscreen(g_window, 0);
        SDL_SetWindowSize(g_window, 1024, 768);
        SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        while (ShowCursor(TRUE) < 0) {}
    } else {
        SDL_SetWindowFullscreen(g_window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
}

bool Platform_IsWindowed(void) {
    return g_windowed;
}

bool Platform_PollEvents(bool* mouseButton0, bool* mouseButton1) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            return false;
        case SDL_MOUSEBUTTONDOWN:
            if (ev.button.button == SDL_BUTTON_LEFT && mouseButton0)  *mouseButton0 = true;
            if (ev.button.button == SDL_BUTTON_RIGHT && mouseButton1) *mouseButton1 = true;
            break;
        case SDL_MOUSEBUTTONUP:
            if (ev.button.button == SDL_BUTTON_LEFT && mouseButton0)  *mouseButton0 = false;
            if (ev.button.button == SDL_BUTTON_RIGHT && mouseButton1) *mouseButton1 = false;
            break;
        case SDL_KEYDOWN:
            if (!ev.key.repeat) {
                if (ev.key.keysym.sym == SDLK_F11 ||
                    (ev.key.keysym.sym == SDLK_RETURN && (ev.key.keysym.mod & KMOD_ALT))) {
                    Platform_SetWindowed(!g_windowed);
                }
            }
            break;
        default:
            break;
        }
    }
    Platform_PollAudioEvents();
    return true;
}
