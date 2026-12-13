// SDL2 audio mixer (WAV effects) and libmpg123 streaming MP3 music player.

#include "audio_sdl.h"
#include "platform_sdl.h"

#include <SDL.h>
#include <mpg123.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

// Declared in Stars.h / defined in Stars.cpp
extern HRESULT HandleGraphEvent(void);
extern bool music_initialized;

namespace {

static const int kAudioFreq     = 44100;
static const int kAudioChannels = 2;

struct ActiveVoice {
    CSound* sound;
    size_t  samplePos;
    float   volume;
};

SDL_AudioDeviceID        g_audioDev       = 0;
bool                     g_mpgInit        = false;
mpg123_handle*           g_mpgHandle      = NULL;
bool                     g_musicPlaying   = false;
bool                     g_musicFinished  = false;
bool                     g_musicLoaded    = false;
std::vector<ActiveVoice> g_voices;
std::vector<int16_t>     g_musicChunk;
std::vector<float>       g_sfxBuf;
float                    g_dcPrevIn[2]  = { 0.0f, 0.0f };
float                    g_dcPrevOut[2] = { 0.0f, 0.0f };

static int16_t FloatToS16SoftClip(float x) {
    // Linear up to 0.9, smooth tanh knee above 0.9 to prevent harsh saturation.
    const float thresh = 0.9f;
    if (x > thresh) {
        x = thresh + (1.0f - thresh) * tanhf((x - thresh) / (1.0f - thresh));
    } else if (x < -thresh) {
        x = -thresh + (1.0f - thresh) * tanhf((x + thresh) / (1.0f - thresh));
    }
    int32_t v = (int32_t)(x * 32767.0f);
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

static void SDLCALL AudioCallback(void* userdata, Uint8* stream, int len) {
    (void)userdata;
    memset(stream, 0, (size_t)len);

    int16_t* out = reinterpret_cast<int16_t*>(stream);
    size_t sampleCount = (size_t)len / sizeof(int16_t);
    if (sampleCount == 0) return;

    // 1. Decode streaming MP3 music into g_musicChunk if active.
    size_t musicSamples = 0;
    if (g_musicPlaying && g_mpgHandle && g_musicLoaded) {
        if (g_musicChunk.size() < sampleCount) {
            g_musicChunk.resize(sampleCount);
        }
        size_t bytesNeeded = sampleCount * sizeof(int16_t);
        size_t totalRead = 0;
        while (totalRead < bytesNeeded) {
            size_t done = 0;
            int err = mpg123_read(g_mpgHandle,
                                  reinterpret_cast<unsigned char*>(&g_musicChunk[0]) + totalRead,
                                  bytesNeeded - totalRead, &done);
            totalRead += done;
            if (err == MPG123_DONE || (err != MPG123_OK && err != MPG123_NEW_FORMAT)) {
                g_musicPlaying = false;
                g_musicFinished = true;
                break;
            }
            if (done == 0 && err == MPG123_OK) {
                break;
            }
        }
        musicSamples = totalRead / sizeof(int16_t);
    }

    // 2. Sum active sound effect voices in float.
    if (g_sfxBuf.size() < sampleCount) {
        g_sfxBuf.resize(sampleCount);
    }
    memset(&g_sfxBuf[0], 0, sampleCount * sizeof(float));

    const float invS16 = 1.0f / 32768.0f;
    for (size_t v = 0; v < g_voices.size(); ) {
        ActiveVoice& voice = g_voices[v];
        const int16_t* src = voice.sound ? voice.sound->Samples() : NULL;
        size_t srcLen = voice.sound ? voice.sound->SampleCount() : 0;
        if (!src || voice.samplePos >= srcLen) {
            g_voices.erase(g_voices.begin() + (ptrdiff_t)v);
            continue;
        }

        size_t avail = srcLen - voice.samplePos;
        size_t toMix = avail < sampleCount ? avail : sampleCount;
        float gain = voice.volume * invS16;
        for (size_t i = 0; i < toMix; ++i) {
            g_sfxBuf[i] += (float)src[voice.samplePos + i] * gain;
        }
        voice.samplePos += toMix;
        if (voice.samplePos >= srcLen) {
            g_voices.erase(g_voices.begin() + (ptrdiff_t)v);
        } else {
            ++v;
        }
    }

    // 3. Remove sub-audible DC offsets from the SFX bus (e.g. sound3.wav's large
    // positive ramp) via a ~25 Hz 1st-order high-pass filter, then combine with
    // music and soft-limit to 16-bit PCM.
    const float kDcR = 0.9965f;
    for (size_t i = 0; i < sampleCount; ++i) {
        int ch = (int)(i & 1);
        float sfxIn = g_sfxBuf[i];
        float sfxOut = sfxIn - g_dcPrevIn[ch] + kDcR * g_dcPrevOut[ch];
        g_dcPrevIn[ch] = sfxIn;
        g_dcPrevOut[ch] = sfxOut;

        float mus = (i < musicSamples) ? ((float)g_musicChunk[i] * invS16) : 0.0f;
        out[i] = FloatToS16SoftClip(mus + sfxOut);
    }
}

static bool EnsureAudioDeviceOpen() {
    if (g_audioDev != 0) return true;

    if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "Wazzal: SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
            return false;
        }
    }

    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = kAudioFreq;
    want.format = AUDIO_S16SYS;
    want.channels = kAudioChannels;
    want.samples = 1024;
    want.callback = AudioCallback;

    g_audioDev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (g_audioDev == 0) {
        fprintf(stderr, "Wazzal: SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_PauseAudioDevice(g_audioDev, 0);
    return true;
}

class LinuxMediaControl : public IMediaControl {
public:
    virtual ULONG Release() {
        LinuxMusic_Shutdown();
        delete this;
        return 0;
    }
    virtual HRESULT Run() {
        if (g_audioDev) SDL_LockAudioDevice(g_audioDev);
        if (g_musicLoaded && g_mpgHandle) {
            g_musicPlaying = true;
            g_musicFinished = false;
        }
        if (g_audioDev) SDL_UnlockAudioDevice(g_audioDev);
        return S_OK;
    }
    virtual HRESULT Stop() {
        if (g_audioDev) SDL_LockAudioDevice(g_audioDev);
        g_musicPlaying = false;
        if (g_audioDev) SDL_UnlockAudioDevice(g_audioDev);
        return S_OK;
    }
    virtual HRESULT GetState(long msTimeout, long* pfs) {
        (void)msTimeout;
        if (!pfs) return E_INVALIDARG;
        if (g_audioDev) SDL_LockAudioDevice(g_audioDev);
        *pfs = g_musicPlaying ? State_Running : State_Stopped;
        if (g_audioDev) SDL_UnlockAudioDevice(g_audioDev);
        return S_OK;
    }
};

class LinuxMediaSeeking : public IMediaSeeking {
public:
    virtual ULONG Release() {
        delete this;
        return 0;
    }
    virtual HRESULT SetPositions(LONGLONG* pCurrent, DWORD dwCurrentFlags,
                                 LONGLONG* pStop, DWORD dwStopFlags) {
        (void)pStop; (void)dwStopFlags;
        if (pCurrent && (dwCurrentFlags & AM_SEEKING_AbsolutePositioning)) {
            if (g_audioDev) SDL_LockAudioDevice(g_audioDev);
            if (g_mpgHandle && g_musicLoaded) {
                mpg123_seek(g_mpgHandle, 0, SEEK_SET);
                g_musicFinished = false;
            }
            if (g_audioDev) SDL_UnlockAudioDevice(g_audioDev);
        }
        return S_OK;
    }
};

} // namespace

// ---------------------------------------------------------------------------
// CSound / CSoundManager
// ---------------------------------------------------------------------------

CSound::CSound(const std::vector<int16_t>& pcm, DWORD maxVoices)
    : m_pcm(pcm), m_maxVoices(maxVoices ? maxVoices : 1) {}

CSound::~CSound() {
    Stop();
}

HRESULT CSound::Play(DWORD dwPriority, DWORD dwFlags, float volume) {
    (void)dwPriority; (void)dwFlags;
    if (g_audioDev == 0 || m_pcm.empty()) return S_OK;

    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    // Match DirectSound SetVolume((1 - volume) * (-10000)) -> -100 dB..0 dB.
    float linearGain = (volume <= 0.0f) ? 0.0f : powf(10.0f, -5.0f * (1.0f - volume));

    SDL_LockAudioDevice(g_audioDev);

    // Match DirectSound CSound::Play() / GetFreeBuffer() behavior (dsutil.cpp):
    // IDirectSoundBuffer::Play() on an already-playing buffer does NOT restart
    // playback from sample 0—it only updates its volume and lets it finish.
    // Stealing/restarting mid-sample causes rapid-fire weapons (e.g. flamer /
    // laser drill) to buzz like a chainsaw instead of cycling smoothly.
    DWORD activeForThis = 0;
    size_t lastIdx = 0;
    for (size_t i = 0; i < g_voices.size(); ++i) {
        if (g_voices[i].sound == this) {
            lastIdx = i;
            activeForThis++;
        }
    }
    if (activeForThis >= m_maxVoices) {
        g_voices[lastIdx].volume = linearGain;
        SDL_UnlockAudioDevice(g_audioDev);
        return S_OK;
    }

    ActiveVoice v;
    v.sound = this;
    v.samplePos = 0;
    v.volume = linearGain;
    g_voices.push_back(v);

    SDL_UnlockAudioDevice(g_audioDev);
    return S_OK;
}

HRESULT CSound::Stop() {
    if (g_audioDev == 0) return S_OK;
    SDL_LockAudioDevice(g_audioDev);
    for (size_t i = 0; i < g_voices.size(); ) {
        if (g_voices[i].sound == this) {
            g_voices.erase(g_voices.begin() + (ptrdiff_t)i);
        } else {
            ++i;
        }
    }
    SDL_UnlockAudioDevice(g_audioDev);
    return S_OK;
}

CSoundManager::CSoundManager() {}

CSoundManager::~CSoundManager() {
    if (g_audioDev != 0) {
        SDL_LockAudioDevice(g_audioDev);
        g_voices.clear();
        SDL_UnlockAudioDevice(g_audioDev);
        if (!g_musicLoaded) {
            SDL_CloseAudioDevice(g_audioDev);
            g_audioDev = 0;
        }
    }
}

HRESULT CSoundManager::Initialize(HWND hWnd, DWORD dwCoopLevel, DWORD dwPrimaryChannels,
                                  DWORD dwPrimaryFreq, DWORD dwPrimaryBitRate) {
    (void)hWnd; (void)dwCoopLevel; (void)dwPrimaryChannels;
    (void)dwPrimaryFreq; (void)dwPrimaryBitRate;
    return EnsureAudioDeviceOpen() ? S_OK : E_FAIL;
}

HRESULT CSoundManager::Create(CSound** ppSound, LPCSTR strWaveFileName, DWORD dwCreationFlags,
                              GUID guid3DAlgorithm, DWORD dwNumBuffers) {
    (void)dwCreationFlags; (void)guid3DAlgorithm;
    if (!ppSound || !strWaveFileName) return E_INVALIDARG;
    *ppSound = NULL;

    SDL_AudioSpec wavSpec;
    Uint8* wavBuf = NULL;
    Uint32 wavLen = 0;
    if (!SDL_LoadWAV(strWaveFileName, &wavSpec, &wavBuf, &wavLen)) {
        fprintf(stderr, "Wazzal: failed to load WAV '%s': %s\n", strWaveFileName, SDL_GetError());
        return E_FAIL;
    }

    SDL_AudioCVT cvt;
    int cvtRes = SDL_BuildAudioCVT(&cvt,
                                   wavSpec.format, wavSpec.channels, wavSpec.freq,
                                   AUDIO_S16SYS, kAudioChannels, kAudioFreq);
    if (cvtRes < 0) {
        fprintf(stderr, "Wazzal: SDL_BuildAudioCVT failed for '%s': %s\n",
                strWaveFileName, SDL_GetError());
        SDL_FreeWAV(wavBuf);
        return E_FAIL;
    }

    std::vector<Uint8> converted;
    size_t finalBytes = 0;
    if (cvtRes == 0) {
        converted.assign(wavBuf, wavBuf + wavLen);
        finalBytes = wavLen;
    } else {
        converted.resize((size_t)wavLen * (size_t)cvt.len_mult);
        memcpy(&converted[0], wavBuf, wavLen);
        cvt.buf = &converted[0];
        cvt.len = (int)wavLen;
        if (SDL_ConvertAudio(&cvt) != 0) {
            fprintf(stderr, "Wazzal: SDL_ConvertAudio failed for '%s': %s\n",
                    strWaveFileName, SDL_GetError());
            SDL_FreeWAV(wavBuf);
            return E_FAIL;
        }
        finalBytes = (size_t)cvt.len_cvt;
    }
    SDL_FreeWAV(wavBuf);

    size_t numSamples = finalBytes / sizeof(int16_t);
    std::vector<int16_t> pcm(numSamples);
    if (numSamples > 0) {
        memcpy(&pcm[0], &converted[0], numSamples * sizeof(int16_t));
    }

    *ppSound = new CSound(pcm, dwNumBuffers);
    return *ppSound ? S_OK : E_OUTOFMEMORY;
}

// ---------------------------------------------------------------------------
// Music Player (libmpg123)
// ---------------------------------------------------------------------------

HRESULT LinuxMusic_Init(IMediaControl** ppControl, IMediaSeeking** ppSeeking) {
    if (!EnsureAudioDeviceOpen()) return E_FAIL;

    if (!g_mpgInit) {
        if (mpg123_init() != MPG123_OK) {
            fprintf(stderr, "Wazzal: mpg123_init failed\n");
            return E_FAIL;
        }
        g_mpgInit = true;
    }

    if (!g_mpgHandle) {
        int err = MPG123_OK;
        g_mpgHandle = mpg123_new(NULL, &err);
        if (!g_mpgHandle) {
            fprintf(stderr, "Wazzal: mpg123_new failed: %s\n", mpg123_plain_strerror(err));
            return E_FAIL;
        }
        mpg123_format_none(g_mpgHandle);
        mpg123_format(g_mpgHandle, kAudioFreq, MPG123_STEREO, MPG123_ENC_SIGNED_16);
    }

    if (ppControl) *ppControl = new LinuxMediaControl();
    if (ppSeeking) *ppSeeking = new LinuxMediaSeeking();
    return S_OK;
}

HRESULT LinuxMusic_LoadAndPlay(int songNumber) {
    if (!g_mpgHandle || g_audioDev == 0) return E_FAIL;

    char path[MAX_PATH];
    sprintf(path, "sound/music%d.mp3", songNumber);

    SDL_LockAudioDevice(g_audioDev);
    g_musicPlaying = false;
    g_musicFinished = false;
    if (g_musicLoaded) {
        mpg123_close(g_mpgHandle);
        g_musicLoaded = false;
    }

    int err = mpg123_open(g_mpgHandle, path);
    if (err != MPG123_OK) {
        SDL_UnlockAudioDevice(g_audioDev);
        fprintf(stderr, "Wazzal: failed to open '%s': %s\n", path, mpg123_strerror(g_mpgHandle));
        return ERROR_FILE_NOT_FOUND;
    }

    long rate = 0;
    int channels = 0, encoding = 0;
    if (mpg123_getformat(g_mpgHandle, &rate, &channels, &encoding) != MPG123_OK) {
        mpg123_close(g_mpgHandle);
        SDL_UnlockAudioDevice(g_audioDev);
        return E_FAIL;
    }

    g_musicLoaded = true;
    g_musicPlaying = true;
    SDL_UnlockAudioDevice(g_audioDev);
    return S_OK;
}

bool LinuxMusic_ConsumeFinished(void) {
    if (g_audioDev == 0) return false;
    SDL_LockAudioDevice(g_audioDev);
    bool finished = g_musicFinished;
    g_musicFinished = false;
    SDL_UnlockAudioDevice(g_audioDev);
    return finished;
}

void LinuxMusic_Shutdown(void) {
    if (g_audioDev != 0) {
        SDL_LockAudioDevice(g_audioDev);
        g_musicPlaying = false;
        g_musicFinished = false;
        if (g_mpgHandle) {
            if (g_musicLoaded) {
                mpg123_close(g_mpgHandle);
                g_musicLoaded = false;
            }
            mpg123_delete(g_mpgHandle);
            g_mpgHandle = NULL;
        }
        SDL_UnlockAudioDevice(g_audioDev);
    } else if (g_mpgHandle) {
        if (g_musicLoaded) {
            mpg123_close(g_mpgHandle);
            g_musicLoaded = false;
        }
        mpg123_delete(g_mpgHandle);
        g_mpgHandle = NULL;
    }

    if (g_mpgInit) {
        mpg123_exit();
        g_mpgInit = false;
    }

    if (g_audioDev != 0 && g_voices.empty()) {
        SDL_CloseAudioDevice(g_audioDev);
        g_audioDev = 0;
    }
}

void Platform_PollAudioEvents(void) {
    if (music_initialized && LinuxMusic_ConsumeFinished()) {
        if (FAILED(HandleGraphEvent())) {
            music_initialized = false;
        }
    }
}
