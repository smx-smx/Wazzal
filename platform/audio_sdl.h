// SDL2 audio mixer (DirectSound replacement) and libmpg123 music player
// (DirectShow replacement) for Wazzal on Linux.

#ifndef WAZZAL_PLATFORM_AUDIO_SDL_H
#define WAZZAL_PLATFORM_AUDIO_SDL_H

#include "win32_compat.h"
#include <vector>

// DirectSound constants used by Stars.cpp
#define DSSCL_PRIORITY      0x00000002
#define DSBCAPS_CTRLVOLUME  0x00000080

// DirectShow constants used by Stars.cpp
#define State_Stopped 0
#define State_Paused  1
#define State_Running 2

#define AM_SEEKING_NoPositioning       0x00
#define AM_SEEKING_AbsolutePositioning 0x01

class CSound {
public:
    CSound(const std::vector<int16_t>& pcm, DWORD maxVoices);
    ~CSound();

    HRESULT Play(DWORD dwPriority, DWORD dwFlags, float volume);
    HRESULT Stop();

    const int16_t* Samples() const { return m_pcm.empty() ? NULL : &m_pcm[0]; }
    size_t SampleCount() const { return m_pcm.size(); }
    DWORD MaxVoices() const { return m_maxVoices; }

private:
    std::vector<int16_t> m_pcm;
    DWORD                m_maxVoices;
};

class CSoundManager {
public:
    CSoundManager();
    ~CSoundManager();

    HRESULT Initialize(HWND hWnd, DWORD dwCoopLevel, DWORD dwPrimaryChannels,
                       DWORD dwPrimaryFreq, DWORD dwPrimaryBitRate);
    HRESULT Create(CSound** ppSound, LPCSTR strWaveFileName, DWORD dwCreationFlags,
                   GUID guid3DAlgorithm, DWORD dwNumBuffers);
};

// Minimal DirectShow-compatible interfaces used by Stars.cpp (Options toggle & CleanUp).
struct IBaseFilter {
    virtual ~IBaseFilter() {}
    virtual ULONG Release() { delete this; return 0; }
};

struct IGraphBuilder {
    virtual ~IGraphBuilder() {}
    virtual ULONG Release() { delete this; return 0; }
};

struct IMediaEventEx {
    virtual ~IMediaEventEx() {}
    virtual ULONG Release() { delete this; return 0; }
};

struct IMediaControl {
    virtual ~IMediaControl() {}
    virtual ULONG Release() = 0;
    virtual HRESULT Run() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT GetState(long msTimeout, long* pfs) = 0;
};

struct IMediaSeeking {
    virtual ~IMediaSeeking() {}
    virtual ULONG Release() = 0;
    virtual HRESULT SetPositions(LONGLONG* pCurrent, DWORD dwCurrentFlags,
                                 LONGLONG* pStop, DWORD dwStopFlags) = 0;
};

// Music control functions called by Stars.cpp's GraphInit / SwapSourceFilter / HandleGraphEvent.
HRESULT LinuxMusic_Init(IMediaControl** ppControl, IMediaSeeking** ppSeeking);
HRESULT LinuxMusic_LoadAndPlay(int songNumber);
bool    LinuxMusic_ConsumeFinished(void);
void    LinuxMusic_Shutdown(void);

#endif // WAZZAL_PLATFORM_AUDIO_SDL_H
