#include "StdInc.h"
#include "CWorldUpscale.h"
#include <vector>
#include <cmath>

namespace WorldUpscale
{
    bool g_bActive = false;
    bool g_bBound = false;

    namespace
    {
        int       ms_iMode = -1;
        UINT      ms_uiFullW = 0;
        UINT      ms_uiFullH = 0;
        UINT      ms_uiW = 0;
        UINT      ms_uiH = 0;
        float     ms_fScaleX = 1.0f;
        float     ms_fScaleY = 1.0f;
        D3DFORMAT ms_colorFormat = D3DFMT_UNKNOWN;
        D3DFORMAT ms_depthFormat = D3DFMT_UNKNOWN;
        DWORD     ms_uiRetryAfter = 0;

        IDirect3DTexture9*      ms_pWorldTex = nullptr;
        IDirect3DSurface9*      ms_pWorldSurf = nullptr;
        IDirect3DSurface9*      ms_pOwnDepth = nullptr;
        IDirect3DTexture9*      ms_pMidTex = nullptr;
        IDirect3DSurface9*      ms_pMidSurf = nullptr;
        IDirect3DStateBlock9*   ms_pStateBlock = nullptr;
        IDirect3DVertexShader9* ms_pVS = nullptr;
        IDirect3DPixelShader9*  ms_pEasu = nullptr;
        IDirect3DPixelShader9*  ms_pRcas = nullptr;
        IDirect3DDevice9*       ms_pShaderDevice = nullptr;
        bool                    ms_bShaderFailed = false;

        IDirect3DSurface9* ms_pSavedRT = nullptr;
        IDirect3DSurface9* ms_pSavedDepth = nullptr;
        IDirect3DSurface9* ms_pActiveDepth = nullptr;
        D3DVIEWPORT9       ms_logicalViewport = {};

        const char kVertexSource[] =
            "float4 main(float4 p : POSITION) : POSITION\n"
            "{\n"
            "    return p;\n"
            "}\n";

        const char kEasuSource[] =
            "sampler2D S : register(s0);\n"
            "float4 C0 : register(c0);\n"
            "float4 C1 : register(c1);\n"
            "float3 T(float2 p, float2 o)\n"
            "{\n"
            "    return tex2Dlod(S, float4((p + o + 0.5) * C1.xy, 0, 0)).rgb;\n"
            "}\n"
            "float L(float3 c)\n"
            "{\n"
            "    return c.b * 0.5 + (c.r * 0.5 + c.g);\n"
            "}\n"
            "void Set(inout float2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE)\n"
            "{\n"
            "    float lenX = 1.0 / max(max(abs(lD - lC), abs(lC - lB)), 1.0 / 65536.0);\n"
            "    float dirX = lD - lB;\n"
            "    dir.x += dirX * w;\n"
            "    lenX = saturate(abs(dirX) * lenX);\n"
            "    len += lenX * lenX * w;\n"
            "    float lenY = 1.0 / max(max(abs(lE - lC), abs(lC - lA)), 1.0 / 65536.0);\n"
            "    float dirY = lE - lA;\n"
            "    dir.y += dirY * w;\n"
            "    lenY = saturate(abs(dirY) * lenY);\n"
            "    len += lenY * lenY * w;\n"
            "}\n"
            "void Tap(inout float3 aC, inout float aW, float2 off, float2 dir, float2 len, float lob, float clp, float3 c)\n"
            "{\n"
            "    float2 v;\n"
            "    v.x = off.x * dir.x + off.y * dir.y;\n"
            "    v.y = off.y * dir.x - off.x * dir.y;\n"
            "    v *= len;\n"
            "    float d2 = min(v.x * v.x + v.y * v.y, clp);\n"
            "    float wB = 0.4 * d2 - 1.0;\n"
            "    float wA = lob * d2 - 1.0;\n"
            "    wB *= wB;\n"
            "    wA *= wA;\n"
            "    wB = 1.5625 * wB - 0.5625;\n"
            "    float w = wB * wA;\n"
            "    aC += c * w;\n"
            "    aW += w;\n"
            "}\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float2 pp = ip * C0.xy + C0.zw;\n"
            "    float2 fp = floor(pp);\n"
            "    pp -= fp;\n"
            "    float3 b = T(fp, float2(0, -1));\n"
            "    float3 c = T(fp, float2(1, -1));\n"
            "    float3 e = T(fp, float2(-1, 0));\n"
            "    float3 f = T(fp, float2(0, 0));\n"
            "    float3 g = T(fp, float2(1, 0));\n"
            "    float3 h = T(fp, float2(2, 0));\n"
            "    float3 i = T(fp, float2(-1, 1));\n"
            "    float3 j = T(fp, float2(0, 1));\n"
            "    float3 k = T(fp, float2(1, 1));\n"
            "    float3 l = T(fp, float2(2, 1));\n"
            "    float3 n = T(fp, float2(0, 2));\n"
            "    float3 o = T(fp, float2(1, 2));\n"
            "    float bL = L(b);\n"
            "    float cL = L(c);\n"
            "    float eL = L(e);\n"
            "    float fL = L(f);\n"
            "    float gL = L(g);\n"
            "    float hL = L(h);\n"
            "    float iL = L(i);\n"
            "    float jL = L(j);\n"
            "    float kL = L(k);\n"
            "    float lL = L(l);\n"
            "    float nL = L(n);\n"
            "    float oL = L(o);\n"
            "    float2 dir = float2(0, 0);\n"
            "    float len = 0;\n"
            "    Set(dir, len, (1 - pp.x) * (1 - pp.y), bL, eL, fL, gL, jL);\n"
            "    Set(dir, len, pp.x * (1 - pp.y), cL, fL, gL, hL, kL);\n"
            "    Set(dir, len, (1 - pp.x) * pp.y, fL, iL, jL, kL, nL);\n"
            "    Set(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);\n"
            "    float dirR = dir.x * dir.x + dir.y * dir.y;\n"
            "    bool zro = dirR < 1.0 / 32768.0;\n"
            "    dirR = zro ? 1.0 : rsqrt(max(dirR, 1.0 / 32768.0));\n"
            "    dir.x = zro ? 1.0 : dir.x;\n"
            "    dir *= dirR;\n"
            "    len = len * 0.5;\n"
            "    len *= len;\n"
            "    float stretch = (dir.x * dir.x + dir.y * dir.y) / max(max(abs(dir.x), abs(dir.y)), 1.0 / 65536.0);\n"
            "    float2 len2 = float2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);\n"
            "    float lob = 0.5 - 0.29 * len;\n"
            "    float clp = 1.0 / lob;\n"
            "    float3 mn = min(min(f, g), min(j, k));\n"
            "    float3 mx = max(max(f, g), max(j, k));\n"
            "    float3 aC = float3(0, 0, 0);\n"
            "    float aW = 0;\n"
            "    Tap(aC, aW, float2(0, -1) - pp, dir, len2, lob, clp, b);\n"
            "    Tap(aC, aW, float2(1, -1) - pp, dir, len2, lob, clp, c);\n"
            "    Tap(aC, aW, float2(-1, 1) - pp, dir, len2, lob, clp, i);\n"
            "    Tap(aC, aW, float2(0, 1) - pp, dir, len2, lob, clp, j);\n"
            "    Tap(aC, aW, float2(0, 0) - pp, dir, len2, lob, clp, f);\n"
            "    Tap(aC, aW, float2(-1, 0) - pp, dir, len2, lob, clp, e);\n"
            "    Tap(aC, aW, float2(1, 1) - pp, dir, len2, lob, clp, k);\n"
            "    Tap(aC, aW, float2(2, 1) - pp, dir, len2, lob, clp, l);\n"
            "    Tap(aC, aW, float2(2, 0) - pp, dir, len2, lob, clp, h);\n"
            "    Tap(aC, aW, float2(1, 0) - pp, dir, len2, lob, clp, g);\n"
            "    Tap(aC, aW, float2(1, 2) - pp, dir, len2, lob, clp, o);\n"
            "    Tap(aC, aW, float2(0, 2) - pp, dir, len2, lob, clp, n);\n"
            "    return float4(min(mx, max(mn, aC / aW)), 1);\n"
            "}\n";

        const char kRcasSource[] =
            "sampler2D S : register(s0);\n"
            "float4 C0 : register(c0);\n"
            "float3 T(float2 p, float2 o)\n"
            "{\n"
            "    return tex2Dlod(S, float4((p + o + 0.5) * C0.zw, 0, 0)).rgb;\n"
            "}\n"
            "float L(float3 c)\n"
            "{\n"
            "    return c.b * 0.5 + (c.r * 0.5 + c.g);\n"
            "}\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float3 b = T(ip, float2(0, -1));\n"
            "    float3 d = T(ip, float2(-1, 0));\n"
            "    float3 e = T(ip, float2(0, 0));\n"
            "    float3 f = T(ip, float2(1, 0));\n"
            "    float3 h = T(ip, float2(0, 1));\n"
            "    float bL = L(b);\n"
            "    float dL = L(d);\n"
            "    float eL = L(e);\n"
            "    float fL = L(f);\n"
            "    float hL = L(h);\n"
            "    float nz = 0.25 * (bL + dL + fL + hL) - eL;\n"
            "    float rng = max(max(max(bL, dL), max(eL, fL)), hL) - min(min(min(bL, dL), min(eL, fL)), hL);\n"
            "    nz = saturate(abs(nz) / max(rng, 1.0 / 65536.0));\n"
            "    nz = 1.0 - 0.5 * nz;\n"
            "    float3 mn4 = min(min(b, d), min(f, h));\n"
            "    float3 mx4 = max(max(b, d), max(f, h));\n"
            "    float3 hitMin = min(mn4, e) / max(4.0 * mx4, 1.0 / 65536.0);\n"
            "    float3 hitMax = (1.0 - max(mx4, e)) / min(4.0 * mn4 - 4.0, -1.0 / 65536.0);\n"
            "    float3 lobeRGB = max(-hitMin, hitMax);\n"
            "    float lobe = max(-0.1875, min(max(lobeRGB.r, max(lobeRGB.g, lobeRGB.b)), 0.0)) * C0.x * nz;\n"
            "    float3 col = (lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0);\n"
            "    return float4(saturate(col), 1);\n"
            "}\n";

        template <class T>
        void SafeRelease(T*& p)
        {
            if (p)
            {
                p->Release();
                p = nullptr;
            }
        }

        bool Compile(const char* szSource, size_t uiLength, const char* szProfile, LPD3DXBUFFER& pOut)
        {
            LPD3DXBUFFER pErrors = nullptr;
            const HRESULT hr = D3DXCompileShader(szSource, static_cast<UINT>(uiLength), nullptr, nullptr, "main", szProfile, D3DXSHADER_OPTIMIZATION_LEVEL3,
                                                 &pOut, &pErrors, nullptr);
            if (FAILED(hr) || !pOut)
            {
                SString strMessage("WorldUpscale: compile %s failed (%08x)", szProfile, hr);
                if (pErrors && pErrors->GetBufferPointer())
                    strMessage += SString(" - %s", static_cast<const char*>(pErrors->GetBufferPointer()));
                WriteDebugEvent(strMessage);
                SafeRelease(pErrors);
                SafeRelease(pOut);
                return false;
            }
            SafeRelease(pErrors);
            return true;
        }

        void ReleaseShaders()
        {
            SafeRelease(ms_pVS);
            SafeRelease(ms_pEasu);
            SafeRelease(ms_pRcas);
            ms_pShaderDevice = nullptr;
        }

        bool EnsureShaders(IDirect3DDevice9* pDevice)
        {
            if (ms_pShaderDevice && ms_pShaderDevice != pDevice)
            {
                ReleaseShaders();
                ms_bShaderFailed = false;
            }
            if (ms_pVS && ms_pEasu && ms_pRcas)
                return true;
            if (ms_bShaderFailed)
                return false;

            D3DCAPS9 caps;
            if (FAILED(pDevice->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0))
            {
                WriteDebugEvent("WorldUpscale: shader model 3 not supported");
                ms_bShaderFailed = true;
                return false;
            }

            LPD3DXBUFFER pVS = nullptr;
            LPD3DXBUFFER pEasu = nullptr;
            LPD3DXBUFFER pRcas = nullptr;
            bool         bOk = Compile(kVertexSource, sizeof(kVertexSource) - 1, "vs_3_0", pVS) &&
                       Compile(kEasuSource, sizeof(kEasuSource) - 1, "ps_3_0", pEasu) && Compile(kRcasSource, sizeof(kRcasSource) - 1, "ps_3_0", pRcas);
            if (bOk)
            {
                bOk = SUCCEEDED(pDevice->CreateVertexShader(static_cast<const DWORD*>(pVS->GetBufferPointer()), &ms_pVS)) &&
                      SUCCEEDED(pDevice->CreatePixelShader(static_cast<const DWORD*>(pEasu->GetBufferPointer()), &ms_pEasu)) &&
                      SUCCEEDED(pDevice->CreatePixelShader(static_cast<const DWORD*>(pRcas->GetBufferPointer()), &ms_pRcas));
            }
            SafeRelease(pVS);
            SafeRelease(pEasu);
            SafeRelease(pRcas);

            if (!bOk)
            {
                ReleaseShaders();
                ms_bShaderFailed = true;
                return false;
            }
            ms_pShaderDevice = pDevice;
            return true;
        }

        LONG ScaleCoord(LONG v, float fScale, UINT uiMax)
        {
            const LONG r = static_cast<LONG>(std::floor(v * fScale + 0.5f));
            return std::max<LONG>(0, std::min<LONG>(r, static_cast<LONG>(uiMax)));
        }

        void ScaleRect(const RECT& in, RECT& out)
        {
            out.left = ScaleCoord(in.left, ms_fScaleX, ms_uiW);
            out.right = ScaleCoord(in.right, ms_fScaleX, ms_uiW);
            out.top = ScaleCoord(in.top, ms_fScaleY, ms_uiH);
            out.bottom = ScaleCoord(in.bottom, ms_fScaleY, ms_uiH);
            if (out.right <= out.left)
                out.right = std::min<LONG>(out.left + 1, ms_uiW);
            if (out.bottom <= out.top)
                out.bottom = std::min<LONG>(out.top + 1, ms_uiH);
        }

        const size_t               kIm2DVertexSize = 28;
        std::vector<unsigned char> ms_im2DBuffer;

        typedef int(__cdecl* FnLine)(void*, int, int, int);
        typedef int(__cdecl* FnTriangle)(void*, int, int, int, int);
        typedef int(__cdecl* FnPrimitive)(int, void*, int);
        typedef int(__cdecl* FnIndexed)(int, void*, int, void*, int);

        FnLine      ms_pfnLine = nullptr;
        FnTriangle  ms_pfnTriangle = nullptr;
        FnPrimitive ms_pfnPrimitive = nullptr;
        FnIndexed   ms_pfnIndexed = nullptr;

        void* ScaledVertices(void* pVertices, int iCount)
        {
            if (!g_bActive || !g_bBound || !pVertices || iCount <= 0 || iCount > 65536)
                return pVertices;
            ms_im2DBuffer.resize(static_cast<size_t>(iCount) * kIm2DVertexSize);
            unsigned char* pOut = ms_im2DBuffer.data();
            memcpy(pOut, pVertices, ms_im2DBuffer.size());
            for (int i = 0; i < iCount; i++)
            {
                float* pPos = reinterpret_cast<float*>(pOut + i * kIm2DVertexSize);
                pPos[0] *= ms_fScaleX;
                pPos[1] *= ms_fScaleY;
            }
            return pOut;
        }

        int __cdecl MyIm2DLine(void* pVertices, int iCount, int a, int b)
        {
            return ms_pfnLine(ScaledVertices(pVertices, iCount), iCount, a, b);
        }

        int __cdecl MyIm2DTriangle(void* pVertices, int iCount, int a, int b, int c)
        {
            return ms_pfnTriangle(ScaledVertices(pVertices, iCount), iCount, a, b, c);
        }

        int __cdecl MyIm2DPrimitive(int iType, void* pVertices, int iCount)
        {
            return ms_pfnPrimitive(iType, ScaledVertices(pVertices, iCount), iCount);
        }

        int __cdecl MyIm2DIndexed(int iType, void* pVertices, int iCount, void* pIndices, int iIndices)
        {
            return ms_pfnIndexed(iType, ScaledVertices(pVertices, iCount), iCount, pIndices, iIndices);
        }

        template <class T>
        void HookSlot(void*& slot, T& pfnOriginal, T pfnMine)
        {
            if (slot == reinterpret_cast<void*>(pfnMine) || !slot)
                return;
            pfnOriginal = reinterpret_cast<T>(slot);
            slot = reinterpret_cast<void*>(pfnMine);
        }
    }

    void SetMode(int iMode)
    {
        ms_iMode = std::max(0, std::min(iMode, 4));
        ms_uiRetryAfter = 0;
        ms_bShaderFailed = false;
        if (ms_iMode == 0 && !g_bActive)
            ReleaseResources();
    }

    int GetMode()
    {
        if (ms_iMode < 0)
        {
            int iMode = 0;
            CVARS_GET("cml_fsr", iMode);
            ms_iMode = std::max(0, std::min(iMode, 4));
        }
        return ms_iMode;
    }

    float GetScale(int iMode)
    {
        switch (iMode)
        {
            case 1:
                return 1.0f / 1.3f;
            case 2:
                return 1.0f / 1.5f;
            case 3:
                return 1.0f / 1.7f;
            case 4:
                return 0.5f;
        }
        return 1.0f;
    }

    bool Prepare(IDirect3DDevice9* pDevice, UINT uiFullWidth, UINT uiFullHeight, D3DFORMAT colorFormat, D3DFORMAT depthFormat)
    {
        if (g_bActive || !pDevice)
            return false;
        if (GetMode() <= 0 || uiFullWidth < 64 || uiFullHeight < 64)
        {
            if (ms_pWorldSurf)
                ReleaseResources();
            return false;
        }

        const float fScale = GetScale(ms_iMode);
        const UINT  uiW = std::max<UINT>(16, static_cast<UINT>(uiFullWidth * fScale + 0.5f));
        const UINT  uiH = std::max<UINT>(16, static_cast<UINT>(uiFullHeight * fScale + 0.5f));

        if (ms_pWorldSurf && (uiW != ms_uiW || uiH != ms_uiH || uiFullWidth != ms_uiFullW || uiFullHeight != ms_uiFullH || colorFormat != ms_colorFormat ||
                              depthFormat != ms_depthFormat))
            ReleaseResources();

        if (!ms_pWorldSurf && ms_uiRetryAfter && GetTickCount32() < ms_uiRetryAfter)
            return false;

        if (!EnsureShaders(pDevice))
            return false;

        if (!ms_pWorldSurf)
        {
            bool bOk = SUCCEEDED(pDevice->CreateTexture(uiW, uiH, 1, D3DUSAGE_RENDERTARGET, colorFormat, D3DPOOL_DEFAULT, &ms_pWorldTex, nullptr)) &&
                       SUCCEEDED(ms_pWorldTex->GetSurfaceLevel(0, &ms_pWorldSurf)) &&
                       SUCCEEDED(pDevice->CreateDepthStencilSurface(uiW, uiH, depthFormat, D3DMULTISAMPLE_NONE, 0, TRUE, &ms_pOwnDepth, nullptr)) &&
                       SUCCEEDED(pDevice->CreateTexture(uiFullWidth, uiFullHeight, 1, D3DUSAGE_RENDERTARGET, colorFormat, D3DPOOL_DEFAULT, &ms_pMidTex, nullptr)) &&
                       SUCCEEDED(ms_pMidTex->GetSurfaceLevel(0, &ms_pMidSurf)) &&
                       SUCCEEDED(pDevice->CreateStateBlock(D3DSBT_ALL, &ms_pStateBlock));
            if (!bOk)
            {
                WriteDebugEvent(SString("WorldUpscale: resource creation failed %ux%u", uiW, uiH));
                ReleaseResources();
                ms_uiRetryAfter = GetTickCount32() + 5000;
                return false;
            }
            ms_uiW = uiW;
            ms_uiH = uiH;
            ms_uiFullW = uiFullWidth;
            ms_uiFullH = uiFullHeight;
            ms_colorFormat = colorFormat;
            ms_depthFormat = depthFormat;
            ms_fScaleX = static_cast<float>(uiW) / uiFullWidth;
            ms_fScaleY = static_cast<float>(uiH) / uiFullHeight;
            ms_uiRetryAfter = 0;
            WriteDebugEvent(SString("WorldUpscale: %ux%u -> %ux%u", uiW, uiH, uiFullWidth, uiFullHeight));
        }
        return true;
    }

    UINT GetWidth() { return ms_uiW; }
    UINT GetHeight() { return ms_uiH; }
    IDirect3DSurface9* GetWorldSurface() { return ms_pWorldSurf; }
    IDirect3DSurface9* GetOwnDepth() { return ms_pOwnDepth; }

    void Activate(IDirect3DDevice9* pDevice, IDirect3DSurface9* pSavedRenderTarget, IDirect3DSurface9* pSavedDepth, IDirect3DSurface9* pActiveDepth,
                  const D3DVIEWPORT9& fullViewport)
    {
        if (!pDevice || !pSavedRenderTarget || !pActiveDepth || !ms_pWorldSurf)
            return;
        SafeRelease(ms_pSavedRT);
        ms_pSavedRT = pSavedRenderTarget;
        ms_pSavedRT->AddRef();
        SafeRelease(ms_pSavedDepth);
        SafeRelease(ms_pActiveDepth);
        ms_pSavedDepth = pSavedDepth;
        ms_pActiveDepth = pActiveDepth;
        if (ms_pSavedDepth)
            ms_pSavedDepth->AddRef();
        ms_pActiveDepth->AddRef();

        pDevice->SetRenderTarget(0, ms_pWorldSurf);
        pDevice->SetDepthStencilSurface(pActiveDepth);
        g_bActive = true;
        g_bBound = true;

        D3DVIEWPORT9 viewport = fullViewport;
        ms_logicalViewport = fullViewport;
        MapViewport(viewport);
        pDevice->SetViewport(&viewport);
        pDevice->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 0, 0, 0), 1.0f, 0);
        if (FAILED(pDevice->Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1.0f, 0)))
            pDevice->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    }

    void Deactivate()
    {
        g_bActive = false;
        g_bBound = false;
        SafeRelease(ms_pSavedDepth);
        SafeRelease(ms_pActiveDepth);
    }

    void Resolve(IDirect3DDevice9* pDevice, bool bDraw)
    {
        IDirect3DSurface9* pTarget = ms_pSavedRT;
        ms_pSavedRT = nullptr;
        if (!pTarget)
            return;

        if (pDevice)
        {
            pDevice->SetRenderTarget(0, pTarget);
            if (bDraw && ms_pWorldTex && ms_pMidSurf && ms_pStateBlock && EnsureShaders(pDevice) && SUCCEEDED(ms_pStateBlock->Capture()))
            {
                const D3DVIEWPORT9 viewport = {0, 0, ms_uiFullW, ms_uiFullH, 0.0f, 1.0f};
                const float        quad[16] = {-1, 1, 0, 1, 1, 1, 0, 1, -1, -1, 0, 1, 1, -1, 0, 1};
                const float        easu[8] = {static_cast<float>(ms_uiW) / ms_uiFullW,
                                       static_cast<float>(ms_uiH) / ms_uiFullH,
                                       0.5f * ms_uiW / ms_uiFullW - 0.5f,
                                       0.5f * ms_uiH / ms_uiFullH - 0.5f,
                                       1.0f / ms_uiW,
                                       1.0f / ms_uiH,
                                       0.0f,
                                       0.0f};
                const float        rcas[4] = {std::exp2(-0.2f), 0.0f, 1.0f / ms_uiFullW, 1.0f / ms_uiFullH};

                pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
                pDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
                pDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
                pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0000000F);
                pDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
                pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
                pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
                pDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
                pDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
                pDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
                pDevice->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
                pDevice->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
                pDevice->SetVertexShader(ms_pVS);
                pDevice->SetFVF(D3DFVF_XYZW);

                pDevice->SetRenderTarget(0, ms_pMidSurf);
                pDevice->SetViewport(&viewport);
                pDevice->SetPixelShader(ms_pEasu);
                pDevice->SetPixelShaderConstantF(0, easu, 2);
                pDevice->SetTexture(0, ms_pWorldTex);
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(float) * 4);

                pDevice->SetRenderTarget(0, pTarget);
                pDevice->SetViewport(&viewport);
                pDevice->SetPixelShader(ms_pRcas);
                pDevice->SetPixelShaderConstantF(0, rcas, 1);
                pDevice->SetTexture(0, ms_pMidTex);
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(float) * 4);

                pDevice->SetTexture(0, nullptr);
                ms_pStateBlock->Apply();
            }
        }
        pTarget->Release();
    }

    void ReleaseResources()
    {
        if (g_bActive)
            Deactivate();
        SafeRelease(ms_pSavedRT);
        SafeRelease(ms_pStateBlock);
        SafeRelease(ms_pWorldSurf);
        SafeRelease(ms_pWorldTex);
        SafeRelease(ms_pOwnDepth);
        SafeRelease(ms_pMidSurf);
        SafeRelease(ms_pMidTex);
        ms_uiW = ms_uiH = ms_uiFullW = ms_uiFullH = 0;
    }

    IDirect3DSurface9* MapRenderTarget(DWORD uiIndex, IDirect3DSurface9* pSurface)
    {
        if (g_bActive && uiIndex == 0 && pSurface && pSurface == ms_pSavedRT)
            return ms_pWorldSurf;
        return pSurface;
    }

    void OnRenderTargetSet(DWORD uiIndex, IDirect3DSurface9* pSurface)
    {
        if (g_bActive && uiIndex == 0)
        {
            g_bBound = (pSurface == ms_pWorldSurf);
            if (g_bBound)
                ms_logicalViewport = {0, 0, ms_uiFullW, ms_uiFullH, 0.0f, 1.0f};
        }
    }

    void SetLogicalViewport(const D3DVIEWPORT9& viewport) { ms_logicalViewport = viewport; }

    bool GetLogicalViewport(D3DVIEWPORT9& viewport)
    {
        if (!g_bActive || !g_bBound || ms_logicalViewport.Width == 0)
            return false;
        viewport = ms_logicalViewport;
        return true;
    }

    IDirect3DSurface9* MapDepth(IDirect3DSurface9* pSurface)
    {
        if (g_bActive && pSurface && pSurface == ms_pSavedDepth && ms_pActiveDepth)
            return ms_pActiveDepth;
        return pSurface;
    }

    void MapViewport(D3DVIEWPORT9& viewport)
    {
        if (!g_bActive || !g_bBound)
            return;
        const LONG x0 = ScaleCoord(viewport.X, ms_fScaleX, ms_uiW);
        const LONG y0 = ScaleCoord(viewport.Y, ms_fScaleY, ms_uiH);
        const LONG x1 = ScaleCoord(viewport.X + viewport.Width, ms_fScaleX, ms_uiW);
        const LONG y1 = ScaleCoord(viewport.Y + viewport.Height, ms_fScaleY, ms_uiH);
        viewport.X = std::min<LONG>(x0, ms_uiW - 1);
        viewport.Y = std::min<LONG>(y0, ms_uiH - 1);
        viewport.Width = std::max<LONG>(1, std::min<LONG>(x1, ms_uiW) - viewport.X);
        viewport.Height = std::max<LONG>(1, std::min<LONG>(y1, ms_uiH) - viewport.Y);
    }

    void MapStretch(IDirect3DSurface9*& pSource, const RECT*& pSourceRect, IDirect3DSurface9*& pDest, const RECT*& pDestRect, RECT& srcTmp, RECT& dstTmp)
    {
        if (!g_bActive || !ms_pSavedRT)
            return;
        if (pSource == ms_pSavedRT)
        {
            pSource = ms_pWorldSurf;
            if (pSourceRect)
            {
                ScaleRect(*pSourceRect, srcTmp);
                pSourceRect = &srcTmp;
            }
        }
        if (pDest == ms_pSavedRT)
        {
            pDest = ms_pWorldSurf;
            if (pDestRect)
            {
                ScaleRect(*pDestRect, dstTmp);
                pDestRect = &dstTmp;
            }
        }
    }

    void InstallIm2DHooks()
    {
        const DWORD dwEngine = *reinterpret_cast<DWORD*>(0xC97B24);
        if (!dwEngine)
            return;
        void** slots = reinterpret_cast<void**>(dwEngine + 0x28);
        HookSlot(slots[0], ms_pfnLine, &MyIm2DLine);
        HookSlot(slots[1], ms_pfnTriangle, &MyIm2DTriangle);
        HookSlot(slots[2], ms_pfnPrimitive, &MyIm2DPrimitive);
        HookSlot(slots[3], ms_pfnIndexed, &MyIm2DIndexed);
    }
}
