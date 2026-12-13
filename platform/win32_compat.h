// POSIX / Linux compatibility definitions for the Win32 subset used by Wazzal.

#ifndef WAZZAL_PLATFORM_WIN32_COMPAT_H
#define WAZZAL_PLATFORM_WIN32_COMPAT_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

typedef int            BOOL;
typedef uint8_t        BYTE;
typedef uint16_t       WORD;
typedef uint32_t       DWORD;
typedef int32_t        LONG;
typedef uint32_t       ULONG;
typedef int64_t        LONGLONG;
typedef int            INT;
typedef unsigned int   UINT;
typedef float          FLOAT;
typedef char           CHAR;
typedef char           TCHAR;
typedef wchar_t        WCHAR;
typedef void           VOID;

typedef void*          LPVOID;
typedef BYTE*          LPBYTE;
typedef DWORD*         LPDWORD;
typedef const char*    LPCSTR;
typedef char*          LPSTR;
typedef const TCHAR*   LPCTSTR;

typedef void*          HINSTANCE;
typedef void*          HWND;
typedef void*          HCURSOR;
typedef void*          HICON;
typedef void*          HACCEL;
typedef void*          HANDLE;
typedef uint16_t       ATOM;
typedef int32_t        HRESULT;

typedef uintptr_t      WPARAM;
typedef intptr_t       LPARAM;
typedef intptr_t       LRESULT;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef WINAPI
#define WINAPI
#endif

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

#define S_OK                 ((HRESULT)0x00000000L)
#define S_FALSE              ((HRESULT)0x00000001L)
#define E_FAIL               ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY        ((HRESULT)0x8007000EL)
#define E_INVALIDARG         ((HRESULT)0x80070057L)
#define ERROR_FILE_NOT_FOUND ((HRESULT)2L)

#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr)    (((HRESULT)(hr)) < 0)

#ifndef SAFE_DELETE
#define SAFE_DELETE(p)       { if(p) { delete (p);     (p)=NULL; } }
#endif
#ifndef SAFE_DELETE_ARRAY
#define SAFE_DELETE_ARRAY(p) { if(p) { delete[] (p);   (p)=NULL; } }
#endif
#ifndef SAFE_RELEASE
#define SAFE_RELEASE(p)      { if(p) { (p)->Release(); (p)=NULL; } }
#endif

#define ZeroMemory(dest, len) memset((dest), 0, (len))

#define IDC_ARROW ((LPCSTR)32512)
#define BI_RGB    0

typedef struct tagRECT {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef struct tagPOINT {
    LONG x;
    LONG y;
} POINT;

typedef struct tagPALETTEENTRY {
    BYTE peRed;
    BYTE peGreen;
    BYTE peBlue;
    BYTE peFlags;
} PALETTEENTRY;

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

typedef struct _GUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} GUID;

extern const GUID GUID_NULL;

typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    CHAR  cFileName[MAX_PATH];
} WIN32_FIND_DATA;

typedef struct __attribute__((packed)) tagBITMAPFILEHEADER {
    WORD  bfType;
    DWORD bfSize;
    WORD  bfReserved1;
    WORD  bfReserved2;
    DWORD bfOffBits;
} BITMAPFILEHEADER;

typedef struct __attribute__((packed)) tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG  biWidth;
    LONG  biHeight;
    WORD  biPlanes;
    WORD  biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG  biXPelsPerMeter;
    LONG  biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

#define wsprintf sprintf

// String conversion helpers used by legacy Win32 code.
char* itoa(int value, char* str, int base);
char* ltoa(long value, char* str, int base);

// Time helpers.
DWORD GetTickCount(void);
void  GetLocalTime(SYSTEMTIME* lpSystemTime);

// Filesystem helpers used by Screenshot / GetScreenshotFileName.
DWORD  GetModuleFileName(HINSTANCE hModule, LPSTR lpFilename, DWORD nSize);
HANDLE FindFirstFile(LPCSTR lpFileName, WIN32_FIND_DATA* lpFindFileData);
BOOL   FindClose(HANDLE hFindFile);

// Mouse / cursor helpers (backed by SDL2).
BOOL    GetCursorPos(POINT* lpPoint);
BOOL    ScreenToClient(HWND hWnd, POINT* lpPoint);
int     ShowCursor(BOOL bShow);
HCURSOR SetCursor(HCURSOR hCursor);
HCURSOR LoadCursor(HINSTANCE hInstance, LPCSTR lpCursorName);

// No-op COM cleanup on Linux.
inline void CoUninitialize(void) {}

#endif // WAZZAL_PLATFORM_WIN32_COMPAT_H
