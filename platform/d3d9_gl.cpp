// OpenGL-backed implementation of the Direct3D 9 and D3DX9 subset used by Wazzal.

#include "d3d9_gl.h"
#include "platform_sdl.h"

#include <SDL.h>
#include <GL/gl.h>
#include <GL/glext.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#ifndef GL_MIRRORED_REPEAT
#define GL_MIRRORED_REPEAT 0x8370
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_GENERATE_MIPMAP
#define GL_GENERATE_MIPMAP 0x8191
#endif
#ifndef GL_POINT_SPRITE
#define GL_POINT_SPRITE 0x8861
#endif
#ifndef GL_COORD_REPLACE
#define GL_COORD_REPLACE 0x8862
#endif
#ifndef GL_LIGHT_MODEL_COLOR_CONTROL
#define GL_LIGHT_MODEL_COLOR_CONTROL 0x81F8
#endif
#ifndef GL_SEPARATE_SPECULAR_COLOR
#define GL_SEPARATE_SPECULAR_COLOR 0x81FA
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

static float DWtoF(DWORD dw) {
    float f = 0.0f;
    memcpy(&f, &dw, sizeof(float));
    return f;
}

static void MatrixIdentity(D3DXMATRIX* pOut) {
    memset(static_cast<D3DMATRIX*>(pOut), 0, sizeof(D3DMATRIX));
    pOut->_11 = pOut->_22 = pOut->_33 = pOut->_44 = 1.0f;
}

static void VectorNormalize(D3DXVECTOR3* v) {
    float len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (len > 0.0f) {
        v->x /= len;
        v->y /= len;
        v->z /= len;
    }
}

static D3DXVECTOR3 VectorCross(const D3DXVECTOR3* a, const D3DXVECTOR3* b) {
    return D3DXVECTOR3(a->y * b->z - a->z * b->y,
                       a->z * b->x - a->x * b->z,
                       a->x * b->y - a->y * b->x);
}

static float VectorDot(const D3DXVECTOR3* a, const D3DXVECTOR3* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

static D3DXMATRIX MatrixMultiply(const D3DXMATRIX& a, const D3DXMATRIX& b) {
    D3DXMATRIX r;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] +
                        a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
        }
    }
    return r;
}

static float Det3x3(const D3DMATRIX& m) {
    return m._11 * (m._22 * m._33 - m._23 * m._32)
         - m._12 * (m._21 * m._33 - m._23 * m._31)
         + m._13 * (m._21 * m._32 - m._22 * m._31);
}

static GLenum BlendToGL(DWORD b) {
    switch (b) {
    case D3DBLEND_ZERO:         return GL_ZERO;
    case D3DBLEND_ONE:          return GL_ONE;
    case D3DBLEND_SRCCOLOR:     return GL_SRC_COLOR;
    case D3DBLEND_INVSRCCOLOR:  return GL_ONE_MINUS_SRC_COLOR;
    case D3DBLEND_SRCALPHA:     return GL_SRC_ALPHA;
    case D3DBLEND_INVSRCALPHA:  return GL_ONE_MINUS_SRC_ALPHA;
    case D3DBLEND_DESTALPHA:    return GL_DST_ALPHA;
    case D3DBLEND_INVDESTALPHA: return GL_ONE_MINUS_DST_ALPHA;
    case D3DBLEND_DESTCOLOR:    return GL_DST_COLOR;
    case D3DBLEND_INVDESTCOLOR: return GL_ONE_MINUS_DST_COLOR;
    default:                    return GL_ONE;
    }
}

static GLint AddressToGL(DWORD addr) {
    switch (addr) {
    case D3DTADDRESS_WRAP:   return GL_REPEAT;
    case D3DTADDRESS_MIRROR: return GL_MIRRORED_REPEAT;
    case D3DTADDRESS_CLAMP:  return GL_CLAMP_TO_EDGE;
    default:                 return GL_REPEAT;
    }
}

static GLenum PrimitiveToGL(D3DPRIMITIVETYPE type, UINT primCount, GLsizei* outVertCount) {
    switch (type) {
    case D3DPT_POINTLIST:
        *outVertCount = (GLsizei)primCount;
        return GL_POINTS;
    case D3DPT_LINELIST:
        *outVertCount = (GLsizei)(primCount * 2);
        return GL_LINES;
    case D3DPT_LINESTRIP:
        *outVertCount = (GLsizei)(primCount + 1);
        return GL_LINE_STRIP;
    case D3DPT_TRIANGLELIST:
        *outVertCount = (GLsizei)(primCount * 3);
        return GL_TRIANGLES;
    case D3DPT_TRIANGLESTRIP:
        *outVertCount = (GLsizei)(primCount + 2);
        return GL_TRIANGLE_STRIP;
    case D3DPT_TRIANGLEFAN:
        *outVertCount = (GLsizei)(primCount + 2);
        return GL_TRIANGLE_FAN;
    default:
        *outVertCount = 0;
        return GL_TRIANGLES;
    }
}

// ---------------------------------------------------------------------------
// D3DX9 Math & Matrix Stack
// ---------------------------------------------------------------------------

HRESULT WINAPI D3DXMatrixLookAtLH(D3DXMATRIX* pOut, const D3DXVECTOR3* pEye,
                                  const D3DXVECTOR3* pAt, const D3DXVECTOR3* pUp) {
    D3DXVECTOR3 zaxis(pAt->x - pEye->x, pAt->y - pEye->y, pAt->z - pEye->z);
    VectorNormalize(&zaxis);
    D3DXVECTOR3 xaxis = VectorCross(pUp, &zaxis);
    VectorNormalize(&xaxis);
    D3DXVECTOR3 yaxis = VectorCross(&zaxis, &xaxis);

    pOut->_11 = xaxis.x; pOut->_12 = yaxis.x; pOut->_13 = zaxis.x; pOut->_14 = 0.0f;
    pOut->_21 = xaxis.y; pOut->_22 = yaxis.y; pOut->_23 = zaxis.y; pOut->_24 = 0.0f;
    pOut->_31 = xaxis.z; pOut->_32 = yaxis.z; pOut->_33 = zaxis.z; pOut->_34 = 0.0f;
    pOut->_41 = -VectorDot(&xaxis, pEye);
    pOut->_42 = -VectorDot(&yaxis, pEye);
    pOut->_43 = -VectorDot(&zaxis, pEye);
    pOut->_44 = 1.0f;
    return S_OK;
}

HRESULT WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX* pOut, FLOAT fovy, FLOAT aspect,
                                          FLOAT zn, FLOAT zf) {
    float h = 1.0f / tanf(fovy * 0.5f);
    float w = h / aspect;

    memset(static_cast<D3DMATRIX*>(pOut), 0, sizeof(D3DMATRIX));
    pOut->_11 = w;
    pOut->_22 = h;
    pOut->_33 = zf / (zf - zn);
    pOut->_34 = 1.0f;
    pOut->_43 = -zn * zf / (zf - zn);
    return S_OK;
}

HRESULT WINAPI D3DXMatrixShadow(D3DXMATRIX* pOut, const D3DXVECTOR4* pLight,
                                const D3DXPLANE* pPlane) {
    float plen = sqrtf(pPlane->a * pPlane->a + pPlane->b * pPlane->b + pPlane->c * pPlane->c);
    D3DXPLANE pl = *pPlane;
    if (plen > 0.0f) {
        pl.a /= plen;
        pl.b /= plen;
        pl.c /= plen;
        pl.d /= plen;
    }

    float dot = pl.a * pLight->x + pl.b * pLight->y +
                pl.c * pLight->z + pl.d * pLight->w;

    pOut->_11 = dot - pLight->x * pl.a;
    pOut->_12 = -pLight->x * pl.b;
    pOut->_13 = -pLight->x * pl.c;
    pOut->_14 = -pLight->x * pl.d;
    pOut->_21 = -pLight->y * pl.a;
    pOut->_22 = dot - pLight->y * pl.b;
    pOut->_23 = -pLight->y * pl.c;
    pOut->_24 = -pLight->y * pl.d;
    pOut->_31 = -pLight->z * pl.a;
    pOut->_32 = -pLight->z * pl.b;
    pOut->_33 = dot - pLight->z * pl.c;
    pOut->_34 = -pLight->z * pl.d;
    pOut->_41 = -pLight->w * pl.a;
    pOut->_42 = -pLight->w * pl.b;
    pOut->_43 = -pLight->w * pl.c;
    pOut->_44 = dot - pLight->w * pl.d;

    // Normalize homogeneous scale when positive so _44 remains 1.0 for GL eye-space math.
    if (dot > 1e-6f) {
        float inv = 1.0f / dot;
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                pOut->m[i][j] *= inv;
    }
    return S_OK;
}

HRESULT WINAPI D3DXPlaneFromPointNormal(D3DXPLANE* pOut, const D3DXVECTOR3* pPoint,
                                        const D3DXVECTOR3* pNormal) {
    pOut->a = pNormal->x;
    pOut->b = pNormal->y;
    pOut->c = pNormal->z;
    pOut->d = -(pNormal->x * pPoint->x + pNormal->y * pPoint->y + pNormal->z * pPoint->z);
    return S_OK;
}

class GLMatrixStack : public ID3DXMatrixStack {
public:
    GLMatrixStack() {
        m_stack.resize(1);
        MatrixIdentity(&m_stack.back());
    }

    virtual ULONG Release() { delete this; return 0; }
    virtual HRESULT Push() { m_stack.push_back(m_stack.back()); return S_OK; }
    virtual HRESULT Pop() { if (m_stack.size() > 1) m_stack.pop_back(); return S_OK; }
    virtual HRESULT LoadIdentity() { MatrixIdentity(&m_stack.back()); return S_OK; }
    virtual HRESULT LoadMatrix(const D3DXMATRIX* pMat) { m_stack.back() = *pMat; return S_OK; }
    virtual HRESULT MultMatrix(const D3DXMATRIX* pMat) {
        m_stack.back() = MatrixMultiply(m_stack.back(), *pMat);
        return S_OK;
    }
    virtual HRESULT TranslateLocal(FLOAT x, FLOAT y, FLOAT z) {
        D3DXMATRIX m;
        MatrixIdentity(&m);
        m._41 = x; m._42 = y; m._43 = z;
        m_stack.back() = MatrixMultiply(m, m_stack.back());
        return S_OK;
    }
    virtual HRESULT ScaleLocal(FLOAT x, FLOAT y, FLOAT z) {
        D3DXMATRIX m;
        MatrixIdentity(&m);
        m._11 = x; m._22 = y; m._33 = z;
        m_stack.back() = MatrixMultiply(m, m_stack.back());
        return S_OK;
    }
    virtual HRESULT RotateYawPitchRollLocal(FLOAT yaw, FLOAT pitch, FLOAT roll) {
        float sr = sinf(roll), cr = cosf(roll);
        float sp = sinf(pitch), cp = cosf(pitch);
        float sy = sinf(yaw), cy = cosf(yaw);

        D3DXMATRIX m;
        memset(static_cast<D3DMATRIX*>(&m), 0, sizeof(D3DMATRIX));
        m._11 = cr * cy + sr * sp * sy;
        m._12 = sr * cp;
        m._13 = -cr * sy + sr * sp * cy;
        m._21 = -sr * cy + cr * sp * sy;
        m._22 = cr * cp;
        m._23 = sr * sy + cr * sp * cy;
        m._31 = cp * sy;
        m._32 = -sp;
        m._33 = cp * cy;
        m._44 = 1.0f;
        m_stack.back() = MatrixMultiply(m, m_stack.back());
        return S_OK;
    }
    virtual D3DXMATRIX* GetTop() { return &m_stack.back(); }

private:
    std::vector<D3DXMATRIX> m_stack;
};

HRESULT WINAPI D3DXCreateMatrixStack(DWORD flags, ID3DXMatrixStack** ppStack) {
    (void)flags;
    if (!ppStack) return D3DERR_INVALIDCALL;
    *ppStack = new GLMatrixStack();
    return *ppStack ? S_OK : E_OUTOFMEMORY;
}

// ---------------------------------------------------------------------------
// OpenGL Vertex Buffer, Texture, Surface
// ---------------------------------------------------------------------------

class GLVertexBuffer : public IDirect3DVertexBuffer9 {
public:
    GLVertexBuffer(UINT length, DWORD fvf) : m_data(length, 0), m_fvf(fvf) {}
    virtual ULONG Release() { delete this; return 0; }
    virtual HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) {
        (void)SizeToLock; (void)Flags;
        if (!ppbData || OffsetToLock > m_data.size()) return D3DERR_INVALIDCALL;
        *ppbData = m_data.empty() ? NULL : (void*)(&m_data[OffsetToLock]);
        return S_OK;
    }
    virtual HRESULT Unlock() { return S_OK; }

    const BYTE* Data() const { return m_data.empty() ? NULL : &m_data[0]; }
    UINT Size() const { return (UINT)m_data.size(); }

private:
    std::vector<BYTE> m_data;
    DWORD m_fvf;
};

class GLTexture : public IDirect3DTexture9 {
public:
    GLTexture(GLuint id, UINT w, UINT h, bool hasMips)
        : m_glTex(id), m_width(w), m_height(h), m_hasMips(hasMips), m_samplerGen(0) {}
    virtual ~GLTexture() {
        if (m_glTex) glDeleteTextures(1, &m_glTex);
    }
    virtual ULONG Release() { delete this; return 0; }

    GLuint m_glTex;
    UINT   m_width;
    UINT   m_height;
    bool   m_hasMips;
    UINT   m_samplerGen;
};

class GLSurface : public IDirect3DSurface9 {
public:
    GLSurface(UINT w, UINT h, D3DFORMAT fmt, D3DPOOL pool, bool backBuffer)
        : m_width(w), m_height(h), m_format(fmt), m_pool(pool),
          m_isBackBuffer(backBuffer), m_glTex(0) {
        if (pool == D3DPOOL_SYSTEMMEM && w > 0 && h > 0) {
            m_pixels.resize(w * h, 0xFF000000u);
        }
    }
    virtual ~GLSurface() {
        if (m_glTex) glDeleteTextures(1, &m_glTex);
    }
    virtual ULONG Release() { delete this; return 0; }
    virtual HRESULT LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) {
        (void)pRect; (void)Flags;
        if (!pLockedRect) return D3DERR_INVALIDCALL;
        if (m_pixels.empty()) m_pixels.resize(m_width * m_height, 0xFF000000u);
        pLockedRect->Pitch = (INT)(m_width * sizeof(DWORD));
        pLockedRect->pBits = (void*)&m_pixels[0];
        return S_OK;
    }
    virtual HRESULT UnlockRect() { return S_OK; }
    virtual HRESULT GetDesc(D3DSURFACE_DESC* pDesc) {
        if (!pDesc) return D3DERR_INVALIDCALL;
        pDesc->Format = m_format;
        pDesc->Pool = m_pool;
        pDesc->Width = m_width;
        pDesc->Height = m_height;
        return S_OK;
    }

    UINT m_width;
    UINT m_height;
    D3DFORMAT m_format;
    D3DPOOL m_pool;
    bool m_isBackBuffer;
    GLuint m_glTex;
    std::vector<DWORD> m_pixels;
};

// ---------------------------------------------------------------------------
// OpenGL Device & D3D9 Factory
// ---------------------------------------------------------------------------

class GLDirect3D9;

class GLDevice9 : public IDirect3DDevice9 {
public:
    GLDevice9(GLDirect3D9* d3d, UINT width, UINT height, bool windowed)
        : m_pD3D(d3d),
          m_backWidth(width),
          m_backHeight(height),
          m_zEnable(true),
          m_zWriteEnable(true),
          m_alphaBlendEnable(false),
          m_lightingEnable(true),
          m_specularEnable(false),
          m_pointSpriteEnable(false),
          m_srcBlend(D3DBLEND_ONE),
          m_dstBlend(D3DBLEND_ZERO),
          m_cullMode(D3DCULL_CCW),
          m_fillMode(D3DFILL_SOLID),
          m_shadeMode(D3DSHADE_GOURAUD),
          m_ambient(0x00000000),
          m_pointSize(1.0f),
          m_addressU(D3DTADDRESS_WRAP),
          m_addressV(D3DTADDRESS_WRAP),
          m_magFilter(D3DTEXF_LINEAR),
          m_minFilter(D3DTEXF_LINEAR),
          m_maxAnisotropy(1),
          m_samplerGen(1),
          m_maxHardwareAniso(1.0f),
          m_hasAniso(false),
          m_currentTex(NULL),
          m_currentVB(NULL),
          m_streamOffset(0),
          m_streamStride(0),
          m_fvf(0),
          m_lightsDirty(true),
          m_materialDirty(true),
          m_projDirty(true)
    {
        (void)windowed;
        MatrixIdentity(&m_world);
        MatrixIdentity(&m_view);
        MatrixIdentity(&m_proj);
        memset(&m_material, 0, sizeof(m_material));
        m_material.Diffuse.r = m_material.Diffuse.g = m_material.Diffuse.b = m_material.Diffuse.a = 1.0f;
        m_material.Ambient.r = m_material.Ambient.g = m_material.Ambient.b = m_material.Ambient.a = 1.0f;
        memset(m_lights, 0, sizeof(m_lights));
        memset(m_lightEnabled, 0, sizeof(m_lightEnabled));

        InitGLDefaults();
    }

    virtual ~GLDevice9() {
        Platform_ShutdownVideo();
    }

    void InitGLDefaults() {
        const char* exts = (const char*)glGetString(GL_EXTENSIONS);
        if (exts && strstr(exts, "GL_EXT_texture_filter_anisotropic") != NULL) {
            m_hasAniso = true;
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &m_maxHardwareAniso);
            if (m_maxHardwareAniso < 1.0f) m_maxHardwareAniso = 1.0f;
        }

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);

        glEnable(GL_CULL_FACE);
        glFrontFace(GL_CW);
        glCullFace(GL_BACK);

        glShadeModel(GL_SMOOTH);
        glEnable(GL_NORMALIZE);
        glEnable(GL_LIGHTING);
        glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);
        glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);

        GLfloat zeroAmb[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zeroAmb);

        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);

        ApplyViewport();
    }

    void ApplyViewport() {
        int vx, vy, vw, vh;
        Platform_GetViewport(&vx, &vy, &vw, &vh);
        glViewport(vx, vy, vw, vh);
    }

    virtual ULONG Release() { delete this; return 0; }
    virtual HRESULT TestCooperativeLevel() { return D3D_OK; }
    virtual HRESULT Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) {
        if (pPresentationParameters) {
            m_backWidth = pPresentationParameters->BackBufferWidth;
            m_backHeight = pPresentationParameters->BackBufferHeight;
        }
        return D3D_OK;
    }
    virtual HRESULT GetDirect3D(IDirect3D9** ppD3D9);
    virtual HRESULT GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* pParameters) {
        if (!pParameters) return D3DERR_INVALIDCALL;
        pParameters->AdapterOrdinal = D3DADAPTER_DEFAULT;
        pParameters->DeviceType = D3DDEVTYPE_HAL;
        pParameters->hFocusWindow = NULL;
        pParameters->BehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
        return S_OK;
    }
    virtual HRESULT GetDeviceCaps(D3DCAPS9* pCaps) {
        if (!pCaps) return D3DERR_INVALIDCALL;
        memset(pCaps, 0, sizeof(*pCaps));
        pCaps->TextureFilterCaps = D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR;
        if (m_hasAniso) {
            pCaps->TextureFilterCaps |= D3DPTFILTERCAPS_MINFANISOTROPIC | D3DPTFILTERCAPS_MAGFANISOTROPIC;
        }
        pCaps->MaxPointSize = 64.0f;
        pCaps->MaxAnisotropy = (DWORD)m_maxHardwareAniso;
        return S_OK;
    }

    virtual HRESULT BeginScene() {
        int dw, dh, vx, vy, vw, vh;
        Platform_GetDrawableSize(&dw, &dh);
        Platform_GetViewport(&vx, &vy, &vw, &vh);
        if (vw != dw || vh != dh) {
            glDisable(GL_SCISSOR_TEST);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glEnable(GL_SCISSOR_TEST);
            glScissor(vx, vy, vw, vh);
        } else {
            glDisable(GL_SCISSOR_TEST);
        }
        glViewport(vx, vy, vw, vh);
        return S_OK;
    }

    virtual HRESULT EndScene() {
        return S_OK;
    }

    virtual HRESULT Present(const RECT* pSourceRect, const RECT* pDestRect,
                            HWND hDestWindowOverride, const void* pDirtyRegion) {
        (void)pSourceRect; (void)pDestRect; (void)hDestWindowOverride; (void)pDirtyRegion;
        Platform_SwapBuffers();
        return S_OK;
    }

    virtual HRESULT Clear(DWORD Count, const RECT* pRects, DWORD Flags,
                          D3DCOLOR Color, float Z, DWORD Stencil) {
        (void)Count; (void)pRects; (void)Stencil;
        ApplyViewport();
        int dw, dh, vx, vy, vw, vh;
        Platform_GetDrawableSize(&dw, &dh);
        Platform_GetViewport(&vx, &vy, &vw, &vh);
        if (vw != dw || vh != dh) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(vx, vy, vw, vh);
        } else {
            glDisable(GL_SCISSOR_TEST);
        }

        GLbitfield mask = 0;
        if (Flags & D3DCLEAR_TARGET) {
            float r = ((Color >> 16) & 0xFF) / 255.0f;
            float g = ((Color >> 8) & 0xFF) / 255.0f;
            float b = (Color & 0xFF) / 255.0f;
            glClearColor(r, g, b, 1.0f);
            mask |= GL_COLOR_BUFFER_BIT;
        }
        if (Flags & D3DCLEAR_ZBUFFER) {
            glDepthMask(GL_TRUE);
            glClearDepth((GLclampd)Z);
            mask |= GL_DEPTH_BUFFER_BIT;
        }
        if (mask) glClear(mask);
        if (Flags & D3DCLEAR_ZBUFFER) {
            glDepthMask(m_zWriteEnable ? GL_TRUE : GL_FALSE);
        }
        return S_OK;
    }

    virtual HRESULT SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) {
        if (!pMatrix) return D3DERR_INVALIDCALL;
        switch (State) {
        case D3DTS_WORLD:
            m_world = *pMatrix;
            break;
        case D3DTS_VIEW:
            m_view = *pMatrix;
            m_lightsDirty = true;
            break;
        case D3DTS_PROJECTION:
            m_proj = *pMatrix;
            m_projDirty = true;
            break;
        }
        return S_OK;
    }

    virtual HRESULT SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) {
        switch (State) {
        case D3DRS_ZENABLE:
            m_zEnable = (Value != 0);
            if (m_zEnable) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
            break;
        case D3DRS_ZWRITEENABLE:
            m_zWriteEnable = (Value != 0);
            glDepthMask(m_zWriteEnable ? GL_TRUE : GL_FALSE);
            break;
        case D3DRS_ALPHABLENDENABLE:
            m_alphaBlendEnable = (Value != 0);
            if (m_alphaBlendEnable) glEnable(GL_BLEND); else glDisable(GL_BLEND);
            break;
        case D3DRS_SRCBLEND:
            m_srcBlend = Value;
            glBlendFunc(BlendToGL(m_srcBlend), BlendToGL(m_dstBlend));
            break;
        case D3DRS_DESTBLEND:
            m_dstBlend = Value;
            glBlendFunc(BlendToGL(m_srcBlend), BlendToGL(m_dstBlend));
            break;
        case D3DRS_CULLMODE:
            m_cullMode = Value;
            if (m_cullMode == D3DCULL_NONE) {
                glDisable(GL_CULL_FACE);
            } else {
                glEnable(GL_CULL_FACE);
                glFrontFace(m_cullMode == D3DCULL_CCW ? GL_CW : GL_CCW);
                glCullFace(GL_BACK);
            }
            break;
        case D3DRS_FILLMODE:
            m_fillMode = Value;
            if (m_fillMode == D3DFILL_WIREFRAME) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            else if (m_fillMode == D3DFILL_POINT) glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
            else glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            break;
        case D3DRS_SHADEMODE:
            m_shadeMode = Value;
            glShadeModel(m_shadeMode == D3DSHADE_FLAT ? GL_FLAT : GL_SMOOTH);
            break;
        case D3DRS_LIGHTING:
            m_lightingEnable = (Value != 0);
            if (m_lightingEnable) glEnable(GL_LIGHTING); else glDisable(GL_LIGHTING);
            break;
        case D3DRS_SPECULARENABLE:
            if (m_specularEnable != (Value != 0)) {
                m_specularEnable = (Value != 0);
                m_materialDirty = true;
                m_lightsDirty = true;
            }
            break;
        case D3DRS_AMBIENT: {
            m_ambient = Value;
            GLfloat amb[4] = {
                ((Value >> 16) & 0xFF) / 255.0f,
                ((Value >> 8) & 0xFF) / 255.0f,
                (Value & 0xFF) / 255.0f,
                1.0f
            };
            glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
            break;
        }
        case D3DRS_POINTSPRITEENABLE:
            m_pointSpriteEnable = (Value != 0);
            if (m_pointSpriteEnable) {
                glEnable(GL_POINT_SPRITE);
                glTexEnvi(GL_POINT_SPRITE, GL_COORD_REPLACE, GL_TRUE);
            } else {
                glTexEnvi(GL_POINT_SPRITE, GL_COORD_REPLACE, GL_FALSE);
                glDisable(GL_POINT_SPRITE);
            }
            break;
        case D3DRS_POINTSIZE:
            m_pointSize = DWtoF(Value);
            if (m_pointSize < 1.0f) m_pointSize = 1.0f;
            break;
        case D3DRS_POINTSIZE_MIN:
        case D3DRS_POINTSCALEENABLE:
        case D3DRS_POINTSCALE_A:
        case D3DRS_POINTSCALE_B:
        case D3DRS_POINTSCALE_C:
        case D3DRS_DEPTHBIAS:
            break;
        }
        return S_OK;
    }

    virtual HRESULT SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) {
        if (Sampler != 0) return S_OK;
        switch (Type) {
        case D3DSAMP_ADDRESSU:      m_addressU = Value; break;
        case D3DSAMP_ADDRESSV:      m_addressV = Value; break;
        case D3DSAMP_MAGFILTER:     m_magFilter = Value; break;
        case D3DSAMP_MINFILTER:     m_minFilter = Value; break;
        case D3DSAMP_MAXANISOTROPY: m_maxAnisotropy = Value; break;
        default: break;
        }
        m_samplerGen++;
        return S_OK;
    }

    virtual HRESULT SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) {
        (void)Stage; (void)Type; (void)Value;
        return S_OK;
    }

    virtual HRESULT SetMaterial(const D3DMATERIAL9* pMaterial) {
        if (!pMaterial) return D3DERR_INVALIDCALL;
        m_material = *pMaterial;
        m_materialDirty = true;
        return S_OK;
    }

    virtual HRESULT SetLight(DWORD Index, const D3DLIGHT9* pLight) {
        if (Index >= 8 || !pLight) return D3DERR_INVALIDCALL;
        m_lights[Index] = *pLight;
        m_lightsDirty = true;
        return S_OK;
    }

    virtual HRESULT LightEnable(DWORD Index, BOOL Enable) {
        if (Index >= 8) return D3DERR_INVALIDCALL;
        m_lightEnabled[Index] = (Enable != 0);
        m_lightsDirty = true;
        return S_OK;
    }

    virtual HRESULT GetLightEnable(DWORD Index, BOOL* pEnable) {
        if (Index >= 8 || !pEnable) return D3DERR_INVALIDCALL;
        *pEnable = m_lightEnabled[Index] ? TRUE : FALSE;
        return S_OK;
    }

    virtual HRESULT SetTexture(DWORD Stage, IDirect3DTexture9* pTexture) {
        if (Stage != 0) return S_OK;
        m_currentTex = static_cast<GLTexture*>(pTexture);
        return S_OK;
    }

    virtual HRESULT SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData,
                                    UINT OffsetInBytes, UINT Stride) {
        if (StreamNumber != 0) return S_OK;
        m_currentVB = static_cast<GLVertexBuffer*>(pStreamData);
        m_streamOffset = OffsetInBytes;
        m_streamStride = Stride;
        return S_OK;
    }

    virtual HRESULT SetFVF(DWORD FVF) {
        m_fvf = FVF;
        return S_OK;
    }

    void ApplyCurrentTexture() {
        if (m_currentTex && m_currentTex->m_glTex) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, m_currentTex->m_glTex);
            if (m_currentTex->m_samplerGen != m_samplerGen) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, AddressToGL(m_addressU));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, AddressToGL(m_addressV));
                GLint magF = (m_magFilter == D3DTEXF_POINT) ? GL_NEAREST : GL_LINEAR;
                GLint minF;
                if (m_minFilter == D3DTEXF_POINT) {
                    minF = m_currentTex->m_hasMips ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
                } else {
                    minF = m_currentTex->m_hasMips ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
                }
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magF);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minF);
                if (m_hasAniso) {
                    float aniso = 1.0f;
                    if (m_minFilter == D3DTEXF_ANISOTROPIC || m_magFilter == D3DTEXF_ANISOTROPIC) {
                        aniso = (float)m_maxAnisotropy;
                        if (aniso < 1.0f) aniso = 1.0f;
                        if (aniso > m_maxHardwareAniso) aniso = m_maxHardwareAniso;
                    }
                    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
                }
                m_currentTex->m_samplerGen = m_samplerGen;
            }
        } else {
            glDisable(GL_TEXTURE_2D);
        }
    }

    void SyncStateForDraw(D3DPRIMITIVETYPE primType) {
        ApplyCurrentTexture();

        if (m_projDirty) {
            D3DMATRIX glProj = m_proj;
            // Remap D3D clip-space Z [0, 1] -> OpenGL clip-space Z [-1, 1]: z' = 2*z - w
            for (int r = 0; r < 4; ++r) {
                glProj.m[r][2] = 2.0f * m_proj.m[r][2] - m_proj.m[r][3];
            }
            glMatrixMode(GL_PROJECTION);
            glLoadMatrixf(&glProj._11);
            m_projDirty = false;
        }

        if (m_materialDirty) {
            GLfloat amb[4] = { m_material.Ambient.r, m_material.Ambient.g, m_material.Ambient.b, m_material.Ambient.a };
            GLfloat dif[4] = { m_material.Diffuse.r, m_material.Diffuse.g, m_material.Diffuse.b, m_material.Diffuse.a };
            GLfloat emi[4] = { m_material.Emissive.r, m_material.Emissive.g, m_material.Emissive.b, m_material.Emissive.a };
            GLfloat spc[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
            if (m_specularEnable) {
                spc[0] = m_material.Specular.r;
                spc[1] = m_material.Specular.g;
                spc[2] = m_material.Specular.b;
                spc[3] = m_material.Specular.a;
            }
            float power = m_material.Power;
            if (power < 0.0f) power = 0.0f;
            if (power > 128.0f) power = 128.0f;
            glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
            glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, dif);
            glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emi);
            glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spc);
            glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, power);
            m_materialDirty = false;
        }

        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(&m_view._11);

        // Guard against singular shadow-projection matrices (det == 0) causing NaN normals
        // in OpenGL's inverse-transpose normal matrix when lights are enabled.
        bool singularWorld = (fabsf(Det3x3(m_world)) < 1e-6f);
        if (singularWorld) {
            for (int i = 0; i < 8; ++i) glDisable(GL_LIGHT0 + i);
            m_lightsDirty = true;
        } else if (m_lightsDirty) {
            for (int i = 0; i < 8; ++i) {
                if (m_lightEnabled[i]) {
                    glEnable(GL_LIGHT0 + i);
                    const D3DLIGHT9& l = m_lights[i];
                    GLfloat amb[4] = { l.Ambient.r, l.Ambient.g, l.Ambient.b, l.Ambient.a };
                    GLfloat dif[4] = { l.Diffuse.r, l.Diffuse.g, l.Diffuse.b, l.Diffuse.a };
                    GLfloat spc[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                    if (m_specularEnable) {
                        spc[0] = l.Specular.r;
                        spc[1] = l.Specular.g;
                        spc[2] = l.Specular.b;
                        spc[3] = l.Specular.a;
                    }
                    glLightfv(GL_LIGHT0 + i, GL_AMBIENT, amb);
                    glLightfv(GL_LIGHT0 + i, GL_DIFFUSE, dif);
                    glLightfv(GL_LIGHT0 + i, GL_SPECULAR, spc);

                    GLfloat pos[4];
                    if (l.Type == D3DLIGHT_DIRECTIONAL) {
                        pos[0] = -l.Direction.x;
                        pos[1] = -l.Direction.y;
                        pos[2] = -l.Direction.z;
                        pos[3] = 0.0f;
                    } else {
                        pos[0] = l.Position.x;
                        pos[1] = l.Position.y;
                        pos[2] = l.Position.z;
                        pos[3] = 1.0f;
                    }
                    glLightfv(GL_LIGHT0 + i, GL_POSITION, pos);
                    glLightf(GL_LIGHT0 + i, GL_CONSTANT_ATTENUATION, l.Attenuation0);
                    glLightf(GL_LIGHT0 + i, GL_LINEAR_ATTENUATION, l.Attenuation1);
                    glLightf(GL_LIGHT0 + i, GL_QUADRATIC_ATTENUATION, l.Attenuation2);
                } else {
                    glDisable(GL_LIGHT0 + i);
                }
            }
            m_lightsDirty = false;
        }

        glMultMatrixf(&m_world._11);

        if (primType == D3DPT_POINTLIST) {
            int vx, vy, vw, vh;
            Platform_GetViewport(&vx, &vy, &vw, &vh);
            float scale = (vh > 0) ? ((float)vh / 768.0f) : 1.0f;
            float sz = m_pointSize * scale;
            if (sz < 1.0f) sz = 1.0f;
            glPointSize(sz);
        }
    }

    void DrawVertexData(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount,
                        const BYTE* basePtr, UINT stride) {
        if (!basePtr || PrimitiveCount == 0 || stride == 0) return;

        GLsizei vertCount = 0;
        GLenum glMode = PrimitiveToGL(PrimitiveType, PrimitiveCount, &vertCount);
        if (vertCount <= 0) return;

        SyncStateForDraw(PrimitiveType);

        const BYTE* p = basePtr + StartVertex * stride;
        size_t offset = 0;

        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(3, GL_FLOAT, (GLsizei)stride, p + offset);
        offset += 3 * sizeof(float);

        if (m_fvf & D3DFVF_NORMAL) {
            glEnableClientState(GL_NORMAL_ARRAY);
            glNormalPointer(GL_FLOAT, (GLsizei)stride, p + offset);
            offset += 3 * sizeof(float);
        } else {
            glDisableClientState(GL_NORMAL_ARRAY);
            glNormal3f(0.0f, 1.0f, 0.0f);
        }

        if (m_fvf & D3DFVF_DIFFUSE) {
            offset += sizeof(DWORD);
        }

        if (m_fvf & D3DFVF_TEX1) {
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, (GLsizei)stride, p + offset);
        } else {
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }

        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glDrawArrays(glMode, 0, vertCount);

        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }

    virtual HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) {
        if (!m_currentVB) return D3DERR_INVALIDCALL;
        const BYTE* base = m_currentVB->Data();
        if (!base) return D3DERR_INVALIDCALL;
        DrawVertexData(PrimitiveType, StartVertex, PrimitiveCount, base + m_streamOffset, m_streamStride);
        return S_OK;
    }

    virtual HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount,
                                    const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) {
        DrawVertexData(PrimitiveType, 0, PrimitiveCount,
                       static_cast<const BYTE*>(pVertexStreamZeroData), VertexStreamZeroStride);
        return S_OK;
    }

    virtual HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool,
                                       IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle) {
        (void)Usage; (void)Pool; (void)pSharedHandle;
        if (!ppVertexBuffer) return D3DERR_INVALIDCALL;
        *ppVertexBuffer = new GLVertexBuffer(Length, FVF);
        return *ppVertexBuffer ? S_OK : E_OUTOFMEMORY;
    }

    virtual HRESULT CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool,
                                                IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) {
        (void)pSharedHandle;
        if (!ppSurface) return D3DERR_INVALIDCALL;
        *ppSurface = new GLSurface(Width, Height, Format, Pool, false);
        return *ppSurface ? S_OK : E_OUTOFMEMORY;
    }

    virtual HRESULT GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type,
                                  IDirect3DSurface9** ppBackBuffer) {
        (void)iSwapChain; (void)iBackBuffer; (void)Type;
        if (!ppBackBuffer) return D3DERR_INVALIDCALL;
        *ppBackBuffer = new GLSurface(m_backWidth, m_backHeight, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, true);
        return *ppBackBuffer ? S_OK : E_OUTOFMEMORY;
    }

    virtual HRESULT StretchRect(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect,
                                IDirect3DSurface9* pDestSurface, const RECT* pDestRect,
                                D3DTEXTUREFILTERTYPE Filter) {
        (void)pDestSurface; (void)Filter;
        GLSurface* src = static_cast<GLSurface*>(pSourceSurface);
        if (!src || !src->m_glTex) return D3DERR_INVALIDCALL;

        float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
        if (pSourceRect && src->m_width > 0 && src->m_height > 0) {
            u0 = (float)pSourceRect->left / (float)src->m_width;
            v0 = (float)pSourceRect->top / (float)src->m_height;
            u1 = (float)pSourceRect->right / (float)src->m_width;
            v1 = (float)pSourceRect->bottom / (float)src->m_height;
        }
        float x0 = 0.0f, y0 = 0.0f, x1 = (float)m_backWidth, y1 = (float)m_backHeight;
        if (pDestRect) {
            x0 = (float)pDestRect->left;
            y0 = (float)pDestRect->top;
            x1 = (float)pDestRect->right;
            y1 = (float)pDestRect->bottom;
        }

        ApplyViewport();

        glDisable(GL_LIGHTING);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glDisable(GL_POINT_SPRITE);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, src->m_glTex);

        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0.0, (double)m_backWidth, (double)m_backHeight, 0.0, -1.0, 1.0);

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();

        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
            glTexCoord2f(u0, v0); glVertex2f(x0, y0);
            glTexCoord2f(u1, v0); glVertex2f(x1, y0);
            glTexCoord2f(u1, v1); glVertex2f(x1, y1);
            glTexCoord2f(u0, v1); glVertex2f(x0, y1);
        glEnd();

        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();

        // Restore D3D-tracked GL state
        if (m_lightingEnable) glEnable(GL_LIGHTING);
        if (m_zEnable) glEnable(GL_DEPTH_TEST);
        glDepthMask(m_zWriteEnable ? GL_TRUE : GL_FALSE);
        if (m_alphaBlendEnable) glEnable(GL_BLEND);
        if (m_cullMode != D3DCULL_NONE) {
            glEnable(GL_CULL_FACE);
            glFrontFace(m_cullMode == D3DCULL_CCW ? GL_CW : GL_CCW);
            glCullFace(GL_BACK);
        }
        if (m_pointSpriteEnable) glEnable(GL_POINT_SPRITE);
        m_projDirty = true;
        return S_OK;
    }

    virtual HRESULT GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface) {
        (void)iSwapChain;
        GLSurface* dst = static_cast<GLSurface*>(pDestSurface);
        if (!dst || dst->m_width == 0 || dst->m_height == 0) return D3DERR_INVALIDCALL;

        int vx, vy, vw, vh;
        Platform_GetViewport(&vx, &vy, &vw, &vh);
        if (vw <= 0 || vh <= 0) return E_FAIL;

        std::vector<DWORD> raw((size_t)vw * (size_t)vh);
        glFinish();
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(vx, vy, vw, vh, GL_BGRA, GL_UNSIGNED_BYTE, &raw[0]);

        dst->m_pixels.resize((size_t)dst->m_width * (size_t)dst->m_height);
        for (UINT y = 0; y < dst->m_height; ++y) {
            // Flip vertically (GL bottom-up -> D3D top-down) and resample if scaled.
            UINT sy = (UINT)(((uint64_t)(dst->m_height - 1 - y) * (uint64_t)vh) / dst->m_height);
            if (sy >= (UINT)vh) sy = (UINT)(vh - 1);
            const DWORD* srcRow = &raw[(size_t)sy * (size_t)vw];
            DWORD* dstRow = &dst->m_pixels[(size_t)y * (size_t)dst->m_width];
            for (UINT x = 0; x < dst->m_width; ++x) {
                UINT sx = (UINT)(((uint64_t)x * (uint64_t)vw) / dst->m_width);
                if (sx >= (UINT)vw) sx = (UINT)(vw - 1);
                dstRow[x] = 0xFF000000u | (srcRow[sx] & 0x00FFFFFFu);
            }
        }
        return S_OK;
    }

private:
    GLDirect3D9* m_pD3D;
    UINT m_backWidth;
    UINT m_backHeight;

    D3DXMATRIX m_world;
    D3DXMATRIX m_view;
    D3DXMATRIX m_proj;

    D3DMATERIAL9 m_material;
    D3DLIGHT9    m_lights[8];
    bool         m_lightEnabled[8];

    bool  m_zEnable;
    bool  m_zWriteEnable;
    bool  m_alphaBlendEnable;
    bool  m_lightingEnable;
    bool  m_specularEnable;
    bool  m_pointSpriteEnable;
    DWORD m_srcBlend;
    DWORD m_dstBlend;
    DWORD m_cullMode;
    DWORD m_fillMode;
    DWORD m_shadeMode;
    DWORD m_ambient;
    float m_pointSize;

    DWORD m_addressU;
    DWORD m_addressV;
    DWORD m_magFilter;
    DWORD m_minFilter;
    DWORD m_maxAnisotropy;
    UINT  m_samplerGen;
    float m_maxHardwareAniso;
    bool  m_hasAniso;

    GLTexture*      m_currentTex;
    GLVertexBuffer* m_currentVB;
    UINT            m_streamOffset;
    UINT            m_streamStride;
    DWORD           m_fvf;

    bool m_lightsDirty;
    bool m_materialDirty;
    bool m_projDirty;
};

class GLDirect3D9 : public IDirect3D9 {
public:
    GLDirect3D9() : m_refCount(1) {}
    void AddRef() { m_refCount++; }
    virtual ULONG Release() {
        if (--m_refCount == 0) {
            delete this;
            return 0;
        }
        return m_refCount;
    }

    virtual HRESULT GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) {
        (void)Adapter;
        if (!pMode) return D3DERR_INVALIDCALL;
        pMode->Width = 1024;
        pMode->Height = 768;
        pMode->RefreshRate = 60;
        pMode->Format = D3DFMT_A8R8G8B8;
        return S_OK;
    }

    virtual HRESULT CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow,
                                 DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters,
                                 IDirect3DDevice9** ppReturnedDeviceInterface) {
        (void)Adapter; (void)DeviceType; (void)hFocusWindow; (void)BehaviorFlags;
        if (!pPresentationParameters || !ppReturnedDeviceInterface) return D3DERR_INVALIDCALL;

        UINT w = pPresentationParameters->BackBufferWidth ? pPresentationParameters->BackBufferWidth : 1024;
        UINT h = pPresentationParameters->BackBufferHeight ? pPresentationParameters->BackBufferHeight : 768;
        bool windowed = (pPresentationParameters->Windowed != 0);

        if (!Platform_InitVideo((int)w, (int)h, windowed)) {
            return E_FAIL;
        }

        *ppReturnedDeviceInterface = new GLDevice9(this, w, h, windowed);
        return *ppReturnedDeviceInterface ? S_OK : E_OUTOFMEMORY;
    }

private:
    ULONG m_refCount;
};

HRESULT GLDevice9::GetDirect3D(IDirect3D9** ppD3D9) {
    if (!ppD3D9 || !m_pD3D) return D3DERR_INVALIDCALL;
    m_pD3D->AddRef();
    *ppD3D9 = m_pD3D;
    return S_OK;
}

IDirect3D9* WINAPI Direct3DCreate9(UINT SDKVersion) {
    (void)SDKVersion;
    return new GLDirect3D9();
}

// ---------------------------------------------------------------------------
// BMP Texture & Surface Loading (SDL_LoadBMP -> OpenGL Texture)
// ---------------------------------------------------------------------------

static SDL_Surface* LoadBmpRGBA(const char* path) {
    SDL_Surface* raw = SDL_LoadBMP(path);
    if (!raw) {
        fprintf(stderr, "Wazzal: failed to load BMP '%s': %s\n", path, SDL_GetError());
        return NULL;
    }
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(raw);
    if (!rgba) {
        fprintf(stderr, "Wazzal: failed to convert BMP '%s': %s\n", path, SDL_GetError());
        return NULL;
    }
    return rgba;
}

HRESULT WINAPI D3DXCreateTextureFromFileExA(LPDIRECT3DDEVICE9 pDevice, LPCSTR pSrcFile,
                                            UINT width, UINT height, UINT mipLevels,
                                            DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                            DWORD filter, DWORD mipFilter, D3DCOLOR colorKey,
                                            D3DXIMAGE_INFO* pSrcInfo, PALETTEENTRY* pPalette,
                                            LPDIRECT3DTEXTURE9* ppTexture) {
    (void)pDevice; (void)width; (void)height; (void)mipLevels; (void)usage;
    (void)format; (void)pool; (void)filter; (void)mipFilter; (void)colorKey; (void)pPalette;

    if (!pSrcFile || !ppTexture) return D3DERR_INVALIDCALL;
    *ppTexture = NULL;

    SDL_Surface* surf = LoadBmpRGBA(pSrcFile);
    if (!surf) return E_FAIL;

    if (pSrcInfo) {
        memset(pSrcInfo, 0, sizeof(*pSrcInfo));
        pSrcInfo->Width = (UINT)surf->w;
        pSrcInfo->Height = (UINT)surf->h;
        pSrcInfo->Depth = 24;
        pSrcInfo->MipLevels = 1;
        pSrcInfo->Format = D3DFMT_A8R8G8B8;
        pSrcInfo->ResourceType = D3DRTYPE_TEXTURE;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surf->w, surf->h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, surf->pixels);

    UINT w = (UINT)surf->w;
    UINT h = (UINT)surf->h;
    SDL_FreeSurface(surf);

    *ppTexture = new GLTexture(texId, w, h, true);
    return S_OK;
}

HRESULT WINAPI D3DXLoadSurfaceFromFileA(LPDIRECT3DSURFACE9 pDestSurface,
                                        const PALETTEENTRY* pDestPalette,
                                        const RECT* pDestRect, LPCSTR pSrcFile,
                                        const RECT* pSrcRect, DWORD filter,
                                        D3DCOLOR colorKey, D3DXIMAGE_INFO* pSrcInfo) {
    (void)pDestPalette; (void)pDestRect; (void)pSrcRect; (void)filter; (void)colorKey;

    GLSurface* dst = static_cast<GLSurface*>(pDestSurface);
    if (!dst || !pSrcFile) return D3DERR_INVALIDCALL;

    SDL_Surface* surf = LoadBmpRGBA(pSrcFile);
    if (!surf) return E_FAIL;

    if (pSrcInfo) {
        memset(pSrcInfo, 0, sizeof(*pSrcInfo));
        pSrcInfo->Width = (UINT)surf->w;
        pSrcInfo->Height = (UINT)surf->h;
        pSrcInfo->Depth = 24;
        pSrcInfo->MipLevels = 1;
        pSrcInfo->Format = D3DFMT_A8R8G8B8;
        pSrcInfo->ResourceType = D3DRTYPE_SURFACE;
    }

    if (dst->m_glTex) {
        glDeleteTextures(1, &dst->m_glTex);
        dst->m_glTex = 0;
    }

    glGenTextures(1, &dst->m_glTex);
    glBindTexture(GL_TEXTURE_2D, dst->m_glTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_FALSE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surf->w, surf->h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, surf->pixels);

    dst->m_width = (UINT)surf->w;
    dst->m_height = (UINT)surf->h;
    SDL_FreeSurface(surf);
    return S_OK;
}
