// OpenGL-backed implementation of the Direct3D 9 and D3DX9 subset used by Wazzal.

#ifndef WAZZAL_PLATFORM_D3D9_GL_H
#define WAZZAL_PLATFORM_D3D9_GL_H

#include "win32_compat.h"

typedef float D3DVALUE;
typedef DWORD D3DCOLOR;

inline D3DCOLOR D3DCOLOR_ARGB(int a, int r, int g, int b) {
    if (a < 0) a = 0; else if (a > 255) a = 255;
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return (((DWORD)a) << 24) | (((DWORD)r) << 16) | (((DWORD)g) << 8) | ((DWORD)b);
}

inline D3DCOLOR D3DCOLOR_RGBA(int r, int g, int b, int a) {
    return D3DCOLOR_ARGB(a, r, g, b);
}

inline D3DCOLOR D3DCOLOR_COLORVALUE(float r, float g, float b, float a) {
    return D3DCOLOR_RGBA((int)(r * 255.0f), (int)(g * 255.0f),
                         (int)(b * 255.0f), (int)(a * 255.0f));
}

#define D3D_SDK_VERSION 32
#define D3DADAPTER_DEFAULT 0
#define D3D_OK S_OK

#define D3DERR_INVALIDCALL      ((HRESULT)0x8876086CL)
#define D3DERR_DEVICELOST       ((HRESULT)0x88760868L)
#define D3DERR_DEVICENOTRESET   ((HRESULT)0x88760869L)

#define D3DCLEAR_TARGET         0x00000001L
#define D3DCLEAR_ZBUFFER        0x00000002L
#define D3DCLEAR_STENCIL        0x00000004L

#define D3DUSAGE_WRITEONLY      0x00000008L
#define D3DLOCK_READONLY        0x00000010L

#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020L
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040L
#define D3DCREATE_PUREDEVICE                0x00000010L

#define D3DFVF_XYZ              0x002
#define D3DFVF_NORMAL           0x010
#define D3DFVF_DIFFUSE          0x040
#define D3DFVF_TEX1             0x100
#define D3DFVF_TEXCOORDSIZE2(CoordIndex) (0)

#define D3DPTFILTERCAPS_MINFLINEAR      0x00000200L
#define D3DPTFILTERCAPS_MINFANISOTROPIC 0x00000400L
#define D3DPTFILTERCAPS_MAGFLINEAR      0x02000000L
#define D3DPTFILTERCAPS_MAGFANISOTROPIC 0x04000000L

#define D3DTTFF_DISABLE         0
#define D3DTTFF_COUNT2          2

#define D3DX_DEFAULT            ((UINT)0xFFFFFFFF)
#define D3DX_DEFAULT_NONPOW2    ((UINT)0xFFFFFFFE)
#define D3DX_FILTER_NONE        0x00000001
#define D3DX_FILTER_POINT       0x00000000
#define D3DX_FILTER_LINEAR      0x00000002

typedef enum _D3DFORMAT {
    D3DFMT_UNKNOWN    = 0,
    D3DFMT_R8G8B8     = 20,
    D3DFMT_A8R8G8B8   = 21,
    D3DFMT_X8R8G8B8   = 22,
    D3DFMT_R5G6B5     = 23,
    D3DFMT_X1R5G5B5   = 24,
    D3DFMT_A1R5G5B5   = 25,
    D3DFMT_A4R4G4B4   = 26,
    D3DFMT_D16        = 80,
    D3DFMT_D24S8      = 75
} D3DFORMAT;

typedef enum _D3DPOOL {
    D3DPOOL_DEFAULT   = 0,
    D3DPOOL_MANAGED   = 1,
    D3DPOOL_SYSTEMMEM = 2
} D3DPOOL;

typedef enum _D3DDEVTYPE {
    D3DDEVTYPE_HAL = 1,
    D3DDEVTYPE_REF = 2
} D3DDEVTYPE;

typedef enum _D3DMULTISAMPLE_TYPE {
    D3DMULTISAMPLE_NONE = 0
} D3DMULTISAMPLE_TYPE;

typedef enum _D3DSWAPEFFECT {
    D3DSWAPEFFECT_DISCARD = 1
} D3DSWAPEFFECT;

typedef enum _D3DBACKBUFFER_TYPE {
    D3DBACKBUFFER_TYPE_MONO = 0
} D3DBACKBUFFER_TYPE;

typedef enum _D3DPRIMITIVETYPE {
    D3DPT_POINTLIST     = 1,
    D3DPT_LINELIST      = 2,
    D3DPT_LINESTRIP     = 3,
    D3DPT_TRIANGLELIST  = 4,
    D3DPT_TRIANGLESTRIP = 5,
    D3DPT_TRIANGLEFAN   = 6
} D3DPRIMITIVETYPE;

typedef enum _D3DTRANSFORMSTATETYPE {
    D3DTS_VIEW       = 2,
    D3DTS_PROJECTION = 3,
    D3DTS_WORLD      = 256
} D3DTRANSFORMSTATETYPE;

typedef enum _D3DRENDERSTATETYPE {
    D3DRS_ZENABLE          = 7,
    D3DRS_FILLMODE         = 8,
    D3DRS_SHADEMODE        = 9,
    D3DRS_ZWRITEENABLE     = 14,
    D3DRS_SRCBLEND         = 19,
    D3DRS_DESTBLEND        = 20,
    D3DRS_CULLMODE         = 22,
    D3DRS_ALPHABLENDENABLE = 27,
    D3DRS_SPECULARENABLE   = 29,
    D3DRS_LIGHTING         = 137,
    D3DRS_AMBIENT          = 139,
    D3DRS_POINTSIZE        = 154,
    D3DRS_POINTSIZE_MIN    = 155,
    D3DRS_POINTSPRITEENABLE = 156,
    D3DRS_POINTSCALEENABLE = 157,
    D3DRS_POINTSCALE_A     = 158,
    D3DRS_POINTSCALE_B     = 159,
    D3DRS_POINTSCALE_C     = 160,
    D3DRS_DEPTHBIAS        = 195
} D3DRENDERSTATETYPE;

typedef enum _D3DSAMPLERSTATETYPE {
    D3DSAMP_ADDRESSU      = 1,
    D3DSAMP_ADDRESSV      = 2,
    D3DSAMP_ADDRESSW      = 3,
    D3DSAMP_MAGFILTER     = 5,
    D3DSAMP_MINFILTER     = 6,
    D3DSAMP_MIPFILTER     = 7,
    D3DSAMP_MAXANISOTROPY = 10
} D3DSAMPLERSTATETYPE;

typedef enum _D3DTEXTURESTAGESTATETYPE {
    D3DTSS_TEXTURETRANSFORMFLAGS = 24
} D3DTEXTURESTAGESTATETYPE;

typedef enum _D3DBLEND {
    D3DBLEND_ZERO         = 1,
    D3DBLEND_ONE          = 2,
    D3DBLEND_SRCCOLOR     = 3,
    D3DBLEND_INVSRCCOLOR  = 4,
    D3DBLEND_SRCALPHA     = 5,
    D3DBLEND_INVSRCALPHA  = 6,
    D3DBLEND_DESTALPHA    = 7,
    D3DBLEND_INVDESTALPHA = 8,
    D3DBLEND_DESTCOLOR    = 9,
    D3DBLEND_INVDESTCOLOR = 10
} D3DBLEND;

typedef enum _D3DCULL {
    D3DCULL_NONE = 1,
    D3DCULL_CW   = 2,
    D3DCULL_CCW  = 3
} D3DCULL;

typedef enum _D3DFILLMODE {
    D3DFILL_POINT     = 1,
    D3DFILL_WIREFRAME = 2,
    D3DFILL_SOLID     = 3
} D3DFILLMODE;

typedef enum _D3DSHADEMODE {
    D3DSHADE_FLAT    = 1,
    D3DSHADE_GOURAUD = 2
} D3DSHADEMODE;

typedef enum _D3DTEXTUREADDRESS {
    D3DTADDRESS_WRAP   = 1,
    D3DTADDRESS_MIRROR = 2,
    D3DTADDRESS_CLAMP  = 3
} D3DTEXTUREADDRESS;

typedef enum _D3DTEXTUREFILTERTYPE {
    D3DTEXF_NONE        = 0,
    D3DTEXF_POINT       = 1,
    D3DTEXF_LINEAR      = 2,
    D3DTEXF_ANISOTROPIC = 3
} D3DTEXTUREFILTERTYPE;

typedef enum _D3DLIGHTTYPE {
    D3DLIGHT_POINT       = 1,
    D3DLIGHT_SPOT        = 2,
    D3DLIGHT_DIRECTIONAL = 3
} D3DLIGHTTYPE;

typedef enum _D3DRESOURCETYPE {
    D3DRTYPE_SURFACE = 1,
    D3DRTYPE_TEXTURE = 3
} D3DRESOURCETYPE;

typedef struct _D3DVECTOR {
    float x;
    float y;
    float z;
} D3DVECTOR;

typedef struct _D3DMATRIX {
    union {
        struct {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
} D3DMATRIX;

typedef struct _D3DCOLORVALUE {
    float r;
    float g;
    float b;
    float a;
} D3DCOLORVALUE;

typedef struct _D3DMATERIAL9 {
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Ambient;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Emissive;
    float         Power;
} D3DMATERIAL9;

typedef struct _D3DLIGHT9 {
    D3DLIGHTTYPE  Type;
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Ambient;
    D3DVECTOR     Position;
    D3DVECTOR     Direction;
    float         Range;
    float         Falloff;
    float         Attenuation0;
    float         Attenuation1;
    float         Attenuation2;
    float         Theta;
    float         Phi;
} D3DLIGHT9;

typedef struct _D3DCAPS9 {
    DWORD TextureFilterCaps;
    float MaxPointSize;
    DWORD MaxAnisotropy;
} D3DCAPS9;

typedef struct _D3DDISPLAYMODE {
    UINT      Width;
    UINT      Height;
    UINT      RefreshRate;
    D3DFORMAT Format;
} D3DDISPLAYMODE;

typedef struct _D3DDEVICE_CREATION_PARAMETERS {
    UINT       AdapterOrdinal;
    D3DDEVTYPE DeviceType;
    HWND       hFocusWindow;
    DWORD      BehaviorFlags;
} D3DDEVICE_CREATION_PARAMETERS;

typedef struct _D3DPRESENT_PARAMETERS_ {
    UINT                BackBufferWidth;
    UINT                BackBufferHeight;
    D3DFORMAT           BackBufferFormat;
    UINT                BackBufferCount;
    D3DMULTISAMPLE_TYPE MultiSampleType;
    DWORD               MultiSampleQuality;
    D3DSWAPEFFECT       SwapEffect;
    HWND                hDeviceWindow;
    BOOL                Windowed;
    BOOL                EnableAutoDepthStencil;
    D3DFORMAT           AutoDepthStencilFormat;
    DWORD               Flags;
    UINT                FullScreen_RefreshRateInHz;
    UINT                PresentationInterval;
} D3DPRESENT_PARAMETERS;

typedef struct _D3DADAPTER_IDENTIFIER9 {
    char Driver[512];
    char Description[512];
} D3DADAPTER_IDENTIFIER9;

typedef struct _D3DLOCKED_RECT {
    INT   Pitch;
    void* pBits;
} D3DLOCKED_RECT;

typedef struct _D3DSURFACE_DESC {
    D3DFORMAT Format;
    D3DPOOL   Pool;
    UINT      Width;
    UINT      Height;
} D3DSURFACE_DESC;

typedef struct D3DXIMAGE_INFO {
    UINT            Width;
    UINT            Height;
    UINT            Depth;
    UINT            MipLevels;
    D3DFORMAT       Format;
    D3DRESOURCETYPE ResourceType;
    DWORD           ImageFileFormat;
} D3DXIMAGE_INFO;

struct D3DXVECTOR3 : public D3DVECTOR {
    D3DXVECTOR3() { x = y = z = 0.0f; }
    D3DXVECTOR3(FLOAT _x, FLOAT _y, FLOAT _z) { x = _x; y = _y; z = _z; }
    D3DXVECTOR3(const FLOAT* pf) { x = pf[0]; y = pf[1]; z = pf[2]; }
};

struct D3DXVECTOR4 {
    FLOAT x, y, z, w;
    D3DXVECTOR4() { x = y = z = w = 0.0f; }
    D3DXVECTOR4(FLOAT _x, FLOAT _y, FLOAT _z, FLOAT _w) { x = _x; y = _y; z = _z; w = _w; }
    D3DXVECTOR4(const FLOAT* pf) { x = pf[0]; y = pf[1]; z = pf[2]; w = pf[3]; }
};

struct D3DXPLANE {
    FLOAT a, b, c, d;
    D3DXPLANE() { a = b = c = d = 0.0f; }
    D3DXPLANE(FLOAT _a, FLOAT _b, FLOAT _c, FLOAT _d) : a(_a), b(_b), c(_c), d(_d) {}
};

struct D3DXMATRIX : public D3DMATRIX {
    D3DXMATRIX() {}
    D3DXMATRIX(const D3DMATRIX& mat) { memcpy(static_cast<D3DMATRIX*>(this), &mat, sizeof(D3DMATRIX)); }
    D3DXMATRIX(FLOAT m00, FLOAT m01, FLOAT m02, FLOAT m03,
               FLOAT m10, FLOAT m11, FLOAT m12, FLOAT m13,
               FLOAT m20, FLOAT m21, FLOAT m22, FLOAT m23,
               FLOAT m30, FLOAT m31, FLOAT m32, FLOAT m33) {
        _11 = m00; _12 = m01; _13 = m02; _14 = m03;
        _21 = m10; _22 = m11; _23 = m12; _24 = m13;
        _31 = m20; _32 = m21; _33 = m22; _34 = m23;
        _41 = m30; _42 = m31; _43 = m32; _44 = m33;
    }
    D3DXMATRIX& operator=(const D3DMATRIX& mat) {
        memcpy(static_cast<D3DMATRIX*>(this), &mat, sizeof(D3DMATRIX));
        return *this;
    }
    FLOAT& operator()(UINT row, UINT col) { return m[row][col]; }
    FLOAT operator()(UINT row, UINT col) const { return m[row][col]; }
};

struct ID3DXMatrixStack {
    virtual ~ID3DXMatrixStack() {}
    virtual ULONG Release() = 0;
    virtual HRESULT Push() = 0;
    virtual HRESULT Pop() = 0;
    virtual HRESULT LoadIdentity() = 0;
    virtual HRESULT LoadMatrix(const D3DXMATRIX* pMat) = 0;
    virtual HRESULT MultMatrix(const D3DXMATRIX* pMat) = 0;
    virtual HRESULT TranslateLocal(FLOAT x, FLOAT y, FLOAT z) = 0;
    virtual HRESULT ScaleLocal(FLOAT x, FLOAT y, FLOAT z) = 0;
    virtual HRESULT RotateYawPitchRollLocal(FLOAT yaw, FLOAT pitch, FLOAT roll) = 0;
    virtual D3DXMATRIX* GetTop() = 0;
};

struct IDirect3D9;
struct IDirect3DDevice9;
struct IDirect3DVertexBuffer9;
struct IDirect3DTexture9;
struct IDirect3DSurface9;

typedef IDirect3D9*             LPDIRECT3D9;
typedef IDirect3DDevice9*       LPDIRECT3DDEVICE9;
typedef IDirect3DVertexBuffer9* LPDIRECT3DVERTEXBUFFER9;
typedef IDirect3DTexture9*      LPDIRECT3DTEXTURE9;
typedef IDirect3DSurface9*      LPDIRECT3DSURFACE9;

struct IDirect3DVertexBuffer9 {
    virtual ~IDirect3DVertexBuffer9() {}
    virtual ULONG Release() = 0;
    virtual HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) = 0;
    virtual HRESULT Unlock() = 0;
};

struct IDirect3DTexture9 {
    virtual ~IDirect3DTexture9() {}
    virtual ULONG Release() = 0;
};

struct IDirect3DSurface9 {
    virtual ~IDirect3DSurface9() {}
    virtual ULONG Release() = 0;
    virtual HRESULT LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) = 0;
    virtual HRESULT UnlockRect() = 0;
    virtual HRESULT GetDesc(D3DSURFACE_DESC* pDesc) = 0;
};

struct IDirect3DDevice9 {
    virtual ~IDirect3DDevice9() {}
    virtual ULONG Release() = 0;
    virtual HRESULT TestCooperativeLevel() = 0;
    virtual HRESULT Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) = 0;
    virtual HRESULT GetDirect3D(IDirect3D9** ppD3D9) = 0;
    virtual HRESULT GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* pParameters) = 0;
    virtual HRESULT GetDeviceCaps(D3DCAPS9* pCaps) = 0;
    virtual HRESULT BeginScene() = 0;
    virtual HRESULT EndScene() = 0;
    virtual HRESULT Present(const RECT* pSourceRect, const RECT* pDestRect,
                            HWND hDestWindowOverride, const void* pDirtyRegion) = 0;
    virtual HRESULT Clear(DWORD Count, const RECT* pRects, DWORD Flags,
                          D3DCOLOR Color, float Z, DWORD Stencil) = 0;
    virtual HRESULT SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) = 0;
    virtual HRESULT SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) = 0;
    virtual HRESULT SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) = 0;
    virtual HRESULT SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) = 0;
    virtual HRESULT SetMaterial(const D3DMATERIAL9* pMaterial) = 0;
    virtual HRESULT SetLight(DWORD Index, const D3DLIGHT9* pLight) = 0;
    virtual HRESULT LightEnable(DWORD Index, BOOL Enable) = 0;
    virtual HRESULT GetLightEnable(DWORD Index, BOOL* pEnable) = 0;
    virtual HRESULT SetTexture(DWORD Stage, IDirect3DTexture9* pTexture) = 0;
    virtual HRESULT SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData,
                                    UINT OffsetInBytes, UINT Stride) = 0;
    virtual HRESULT SetFVF(DWORD FVF) = 0;
    virtual HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) = 0;
    virtual HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount,
                                    const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) = 0;
    virtual HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool,
                                       IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle) = 0;
    virtual HRESULT CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool,
                                                IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) = 0;
    virtual HRESULT GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type,
                                  IDirect3DSurface9** ppBackBuffer) = 0;
    virtual HRESULT StretchRect(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect,
                                IDirect3DSurface9* pDestSurface, const RECT* pDestRect,
                                D3DTEXTUREFILTERTYPE Filter) = 0;
    virtual HRESULT GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface) = 0;
};

struct IDirect3D9 {
    virtual ~IDirect3D9() {}
    virtual ULONG Release() = 0;
    virtual HRESULT GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) = 0;
    virtual HRESULT CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow,
                                 DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters,
                                 IDirect3DDevice9** ppReturnedDeviceInterface) = 0;
};

IDirect3D9* WINAPI Direct3DCreate9(UINT SDKVersion);

// D3DX9 math & asset loading helpers
HRESULT WINAPI D3DXMatrixLookAtLH(D3DXMATRIX* pOut, const D3DXVECTOR3* pEye,
                                  const D3DXVECTOR3* pAt, const D3DXVECTOR3* pUp);
HRESULT WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX* pOut, FLOAT fovy, FLOAT aspect,
                                          FLOAT zn, FLOAT zf);
HRESULT WINAPI D3DXMatrixShadow(D3DXMATRIX* pOut, const D3DXVECTOR4* pLight,
                                const D3DXPLANE* pPlane);
HRESULT WINAPI D3DXPlaneFromPointNormal(D3DXPLANE* pOut, const D3DXVECTOR3* pPoint,
                                        const D3DXVECTOR3* pNormal);
HRESULT WINAPI D3DXCreateMatrixStack(DWORD flags, ID3DXMatrixStack** ppStack);

HRESULT WINAPI D3DXCreateTextureFromFileExA(LPDIRECT3DDEVICE9 pDevice, LPCSTR pSrcFile,
                                            UINT width, UINT height, UINT mipLevels,
                                            DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                            DWORD filter, DWORD mipFilter, D3DCOLOR colorKey,
                                            D3DXIMAGE_INFO* pSrcInfo, PALETTEENTRY* pPalette,
                                            LPDIRECT3DTEXTURE9* ppTexture);
HRESULT WINAPI D3DXLoadSurfaceFromFileA(LPDIRECT3DSURFACE9 pDestSurface,
                                        const PALETTEENTRY* pDestPalette,
                                        const RECT* pDestRect, LPCSTR pSrcFile,
                                        const RECT* pSrcRect, DWORD filter,
                                        D3DCOLOR colorKey, D3DXIMAGE_INFO* pSrcInfo);

#endif // WAZZAL_PLATFORM_D3D9_GL_H
