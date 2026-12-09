#include "StdInc.h"
#include "CWorldLook.h"
#include <cmath>

namespace WorldLook
{
    namespace
    {
        bool  ms_bLoaded = false;
        bool  ms_bEnabled = false;
        float ms_fBloom = 0.4f;
        float ms_fVibrance = 0.5f;

        UINT      ms_uiW = 0;
        UINT      ms_uiH = 0;
        D3DFORMAT ms_format = D3DFMT_UNKNOWN;
        DWORD     ms_uiRetryAfter = 0;

        IDirect3DTexture9*      ms_pSceneTex = nullptr;
        IDirect3DSurface9*      ms_pSceneSurf = nullptr;
        IDirect3DTexture9*      ms_pTex[4] = {};
        IDirect3DSurface9*      ms_pSurf[4] = {};
        UINT                    ms_uiTexW[4] = {};
        UINT                    ms_uiTexH[4] = {};
        IDirect3DStateBlock9*   ms_pStateBlock = nullptr;
        IDirect3DVertexShader9* ms_pVS = nullptr;
        IDirect3DPixelShader9*  ms_pDown = nullptr;
        IDirect3DPixelShader9*  ms_pBlur = nullptr;
        IDirect3DPixelShader9*  ms_pFinal = nullptr;
        IDirect3DDevice9*       ms_pShaderDevice = nullptr;
        bool                    ms_bShaderFailed = false;

        const char kVertexSource[] =
            "float4 main(float4 p : POSITION) : POSITION\n"
            "{\n"
            "    return p;\n"
            "}\n";

        const char kDownSource[] =
            "sampler2D S : register(s0);\n"
            "float4 C0 : register(c0);\n"
            "float4 C1 : register(c1);\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float2 uv = (ip + 0.5) * C0.xy;\n"
            "    float2 o = C0.zw;\n"
            "    float3 c = tex2Dlod(S, float4(uv + float2(-o.x, -o.y), 0, 0)).rgb;\n"
            "    c += tex2Dlod(S, float4(uv + float2(o.x, -o.y), 0, 0)).rgb;\n"
            "    c += tex2Dlod(S, float4(uv + float2(-o.x, o.y), 0, 0)).rgb;\n"
            "    c += tex2Dlod(S, float4(uv + float2(o.x, o.y), 0, 0)).rgb;\n"
            "    c *= 0.25;\n"
            "    if (C1.z > 0.5)\n"
            "    {\n"
            "        float br = dot(c, float3(0.2126, 0.7152, 0.0722));\n"
            "        float soft = clamp(br - C1.x + C1.y, 0.0, 2.0 * C1.y);\n"
            "        soft = soft * soft / (4.0 * C1.y + 0.0001);\n"
            "        c *= max(soft, br - C1.x) / max(br, 0.0001);\n"
            "    }\n"
            "    return float4(c, 1);\n"
            "}\n";

        const char kBlurSource[] =
            "sampler2D S : register(s0);\n"
            "float4 C0 : register(c0);\n"
            "float4 C1 : register(c1);\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float2 uv = (ip + 0.5) * C0.xy;\n"
            "    float2 d = C1.xy;\n"
            "    float3 c = tex2Dlod(S, float4(uv, 0, 0)).rgb * 0.2270270270;\n"
            "    c += (tex2Dlod(S, float4(uv + d * 1.3846153846, 0, 0)).rgb + tex2Dlod(S, float4(uv - d * 1.3846153846, 0, 0)).rgb) * 0.3162162162;\n"
            "    c += (tex2Dlod(S, float4(uv + d * 3.2307692308, 0, 0)).rgb + tex2Dlod(S, float4(uv - d * 3.2307692308, 0, 0)).rgb) * 0.0702702703;\n"
            "    return float4(c, 1);\n"
            "}\n";

        const char kFinalSource[] =
            "sampler2D S0 : register(s0);\n"
            "sampler2D S1 : register(s1);\n"
            "sampler2D S2 : register(s2);\n"
            "float4 C0 : register(c0);\n"
            "float4 C1 : register(c1);\n"
            "float4 C2 : register(c2);\n"
            "float3 Aces(float3 x)\n"
            "{\n"
            "    return (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);\n"
            "}\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float2 uv = (ip + 0.5) * C0.xy;\n"
            "    float3 c = tex2Dlod(S0, float4(uv, 0, 0)).rgb;\n"
            "    float3 b = tex2Dlod(S1, float4(uv, 0, 0)).rgb * 0.55 + tex2Dlod(S2, float4(uv, 0, 0)).rgb * 0.45;\n"
            "    float3 l = pow(max(c, 0.0), 2.2) + pow(max(b, 0.0), 2.2) * C1.x;\n"
            "    l = Aces(l * C1.y) * C1.z;\n"
            "    c = pow(saturate(l), 1.0 / 2.2);\n"
            "    c = lerp(c, c * c * (3.0 - 2.0 * c), C2.y);\n"
            "    float y = dot(c, float3(0.2126, 0.7152, 0.0722));\n"
            "    float sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));\n"
            "    c = lerp(float3(y, y, y), c, 1.0 + C1.w * (1.0 - sat));\n"
            "    c *= float3(1.0 + C2.x, 1.0, 1.0 - C2.x);\n"
            "    return float4(saturate(c), 1);\n"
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

        float AcesScalar(float x) { return (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f); }

        bool Compile(const char* szSource, size_t uiLength, const char* szProfile, LPD3DXBUFFER& pOut)
        {
            LPD3DXBUFFER  pErrors = nullptr;
            const HRESULT hr = D3DXCompileShader(szSource, static_cast<UINT>(uiLength), nullptr, nullptr, "main", szProfile, D3DXSHADER_OPTIMIZATION_LEVEL3,
                                                 &pOut, &pErrors, nullptr);
            if (FAILED(hr) || !pOut)
            {
                SString strMessage("WorldLook: compile %s failed (%08x)", szProfile, hr);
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
            SafeRelease(ms_pDown);
            SafeRelease(ms_pBlur);
            SafeRelease(ms_pFinal);
            ms_pShaderDevice = nullptr;
        }

        bool CreatePS(IDirect3DDevice9* pDevice, const char* szSource, size_t uiLength, IDirect3DPixelShader9*& pOut)
        {
            LPD3DXBUFFER pCode = nullptr;
            bool         bOk = Compile(szSource, uiLength, "ps_3_0", pCode) &&
                       SUCCEEDED(pDevice->CreatePixelShader(static_cast<const DWORD*>(pCode->GetBufferPointer()), &pOut));
            SafeRelease(pCode);
            return bOk;
        }

        bool EnsureShaders(IDirect3DDevice9* pDevice)
        {
            if (ms_pShaderDevice && ms_pShaderDevice != pDevice)
            {
                ReleaseShaders();
                ms_bShaderFailed = false;
            }
            if (ms_pVS && ms_pDown && ms_pBlur && ms_pFinal)
                return true;
            if (ms_bShaderFailed)
                return false;

            D3DCAPS9 caps;
            if (FAILED(pDevice->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0))
            {
                WriteDebugEvent("WorldLook: shader model 3 not supported");
                ms_bShaderFailed = true;
                return false;
            }

            LPD3DXBUFFER pVS = nullptr;
            bool         bOk = Compile(kVertexSource, sizeof(kVertexSource) - 1, "vs_3_0", pVS) &&
                       SUCCEEDED(pDevice->CreateVertexShader(static_cast<const DWORD*>(pVS->GetBufferPointer()), &ms_pVS));
            SafeRelease(pVS);
            bOk = bOk && CreatePS(pDevice, kDownSource, sizeof(kDownSource) - 1, ms_pDown) && CreatePS(pDevice, kBlurSource, sizeof(kBlurSource) - 1, ms_pBlur) &&
                  CreatePS(pDevice, kFinalSource, sizeof(kFinalSource) - 1, ms_pFinal);
            if (!bOk)
            {
                ReleaseShaders();
                ms_bShaderFailed = true;
                return false;
            }
            ms_pShaderDevice = pDevice;
            return true;
        }

        void ReleaseTextures()
        {
            SafeRelease(ms_pSceneSurf);
            SafeRelease(ms_pSceneTex);
            for (int i = 0; i < 4; i++)
            {
                SafeRelease(ms_pSurf[i]);
                SafeRelease(ms_pTex[i]);
                ms_uiTexW[i] = ms_uiTexH[i] = 0;
            }
            SafeRelease(ms_pStateBlock);
            ms_uiW = ms_uiH = 0;
        }

        bool EnsureTextures(IDirect3DDevice9* pDevice, UINT uiW, UINT uiH, D3DFORMAT format)
        {
            if (ms_pSceneSurf && uiW == ms_uiW && uiH == ms_uiH && format == ms_format)
                return true;
            ReleaseTextures();
            if (ms_uiRetryAfter && GetTickCount32() < ms_uiRetryAfter)
                return false;

            const UINT sizes[4][2] = {{std::max<UINT>(1, uiW / 4), std::max<UINT>(1, uiH / 4)},
                                      {std::max<UINT>(1, uiW / 4), std::max<UINT>(1, uiH / 4)},
                                      {std::max<UINT>(1, uiW / 8), std::max<UINT>(1, uiH / 8)},
                                      {std::max<UINT>(1, uiW / 8), std::max<UINT>(1, uiH / 8)}};
            bool bOk = SUCCEEDED(pDevice->CreateTexture(uiW, uiH, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &ms_pSceneTex, nullptr)) &&
                       SUCCEEDED(ms_pSceneTex->GetSurfaceLevel(0, &ms_pSceneSurf));
            for (int i = 0; bOk && i < 4; i++)
            {
                bOk = SUCCEEDED(pDevice->CreateTexture(sizes[i][0], sizes[i][1], 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &ms_pTex[i], nullptr)) &&
                      SUCCEEDED(ms_pTex[i]->GetSurfaceLevel(0, &ms_pSurf[i]));
                ms_uiTexW[i] = sizes[i][0];
                ms_uiTexH[i] = sizes[i][1];
            }
            bOk = bOk && SUCCEEDED(pDevice->CreateStateBlock(D3DSBT_ALL, &ms_pStateBlock));
            if (!bOk)
            {
                WriteDebugEvent(SString("WorldLook: resource creation failed %ux%u", uiW, uiH));
                ReleaseTextures();
                ms_uiRetryAfter = GetTickCount32() + 5000;
                return false;
            }
            ms_uiW = uiW;
            ms_uiH = uiH;
            ms_format = format;
            ms_uiRetryAfter = 0;
            WriteDebugEvent(SString("WorldLook: %ux%u", uiW, uiH));
            return true;
        }

        void DrawPass(IDirect3DDevice9* pDevice, IDirect3DSurface9* pTarget, UINT uiW, UINT uiH, IDirect3DPixelShader9* pShader, const float* pConstants,
                      UINT uiVectors)
        {
            static const float quad[16] = {-1, 1, 0, 1, 1, 1, 0, 1, -1, -1, 0, 1, 1, -1, 0, 1};
            const D3DVIEWPORT9 viewport = {0, 0, uiW, uiH, 0.0f, 1.0f};
            pDevice->SetRenderTarget(0, pTarget);
            pDevice->SetViewport(&viewport);
            pDevice->SetPixelShader(pShader);
            pDevice->SetPixelShaderConstantF(0, pConstants, uiVectors);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(float) * 4);
        }

        void SetSampler(IDirect3DDevice9* pDevice, DWORD uiStage)
        {
            pDevice->SetSamplerState(uiStage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            pDevice->SetSamplerState(uiStage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            pDevice->SetSamplerState(uiStage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            pDevice->SetSamplerState(uiStage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            pDevice->SetSamplerState(uiStage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            pDevice->SetSamplerState(uiStage, D3DSAMP_SRGBTEXTURE, FALSE);
            pDevice->SetSamplerState(uiStage, D3DSAMP_MAXMIPLEVEL, 0);
        }
    }

    void Refresh()
    {
        ms_bEnabled = CVARS_GET_VALUE<bool>("cml_look");
        ms_fBloom = std::max(0, std::min(CVARS_GET_VALUE<int>("cml_look_bloom"), 100)) / 100.0f;
        ms_fVibrance = std::max(0, std::min(CVARS_GET_VALUE<int>("cml_look_vib"), 100)) / 100.0f;
        ms_bLoaded = true;
        ms_bShaderFailed = false;
        ms_uiRetryAfter = 0;
        if (!ms_bEnabled)
            ReleaseResources();
    }

    void Apply(IDirect3DDevice9* pDevice)
    {
        if (!ms_bLoaded)
            Refresh();
        if (!ms_bEnabled || !pDevice)
            return;

        IDirect3DSurface9* pTarget = nullptr;
        if (FAILED(pDevice->GetRenderTarget(0, &pTarget)) || !pTarget)
            return;
        D3DSURFACE_DESC desc;
        const bool      bDesc = SUCCEEDED(pTarget->GetDesc(&desc));
        if (!bDesc || desc.Width < 64 || desc.Height < 64 || !EnsureShaders(pDevice) || !EnsureTextures(pDevice, desc.Width, desc.Height, desc.Format) ||
            FAILED(ms_pStateBlock->Capture()))
        {
            pTarget->Release();
            return;
        }

        if (FAILED(pDevice->StretchRect(pTarget, nullptr, ms_pSceneSurf, nullptr, D3DTEXF_NONE)))
        {
            pTarget->Release();
            return;
        }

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
        for (DWORD s = 0; s < 3; s++)
            SetSampler(pDevice, s);
        pDevice->SetVertexShader(ms_pVS);
        pDevice->SetFVF(D3DFVF_XYZW);

        const float fW = static_cast<float>(ms_uiW), fH = static_cast<float>(ms_uiH);
        const float w0 = static_cast<float>(ms_uiTexW[0]), h0 = static_cast<float>(ms_uiTexH[0]);
        const float w2 = static_cast<float>(ms_uiTexW[2]), h2 = static_cast<float>(ms_uiTexH[2]);

        const float down0[8] = {1.0f / w0, 1.0f / h0, 1.0f / fW, 1.0f / fH, 0.72f, 0.18f, 1.0f, 0.0f};
        pDevice->SetTexture(0, ms_pSceneTex);
        DrawPass(pDevice, ms_pSurf[0], ms_uiTexW[0], ms_uiTexH[0], ms_pDown, down0, 2);

        const float blurH0[8] = {1.0f / w0, 1.0f / h0, 0, 0, 1.0f / w0, 0.0f, 0, 0};
        pDevice->SetTexture(0, ms_pTex[0]);
        DrawPass(pDevice, ms_pSurf[1], ms_uiTexW[1], ms_uiTexH[1], ms_pBlur, blurH0, 2);
        const float blurV0[8] = {1.0f / w0, 1.0f / h0, 0, 0, 0.0f, 1.0f / h0, 0, 0};
        pDevice->SetTexture(0, ms_pTex[1]);
        DrawPass(pDevice, ms_pSurf[0], ms_uiTexW[0], ms_uiTexH[0], ms_pBlur, blurV0, 2);

        const float down2[8] = {1.0f / w2, 1.0f / h2, 0.5f / w0, 0.5f / h0, 0.0f, 0.0f, 0.0f, 0.0f};
        pDevice->SetTexture(0, ms_pTex[0]);
        DrawPass(pDevice, ms_pSurf[2], ms_uiTexW[2], ms_uiTexH[2], ms_pDown, down2, 2);
        const float blurH2[8] = {1.0f / w2, 1.0f / h2, 0, 0, 1.0f / w2, 0.0f, 0, 0};
        pDevice->SetTexture(0, ms_pTex[2]);
        DrawPass(pDevice, ms_pSurf[3], ms_uiTexW[3], ms_uiTexH[3], ms_pBlur, blurH2, 2);
        const float blurV2[8] = {1.0f / w2, 1.0f / h2, 0, 0, 0.0f, 1.0f / h2, 0, 0};
        pDevice->SetTexture(0, ms_pTex[3]);
        DrawPass(pDevice, ms_pSurf[2], ms_uiTexW[2], ms_uiTexH[2], ms_pBlur, blurV2, 2);

        const float fExposure = 0.85f;
        const float fNormalize = 1.0f / AcesScalar(fExposure);
        const float fin[12] = {1.0f / fW, 1.0f / fH, 0, 0, ms_fBloom * 1.2f, fExposure, fNormalize, ms_fVibrance * 0.9f, 0.015f, 0.18f, 0, 0};
        pDevice->SetTexture(0, ms_pSceneTex);
        pDevice->SetTexture(1, ms_pTex[0]);
        pDevice->SetTexture(2, ms_pTex[2]);
        DrawPass(pDevice, pTarget, ms_uiW, ms_uiH, ms_pFinal, fin, 3);

        pDevice->SetTexture(0, nullptr);
        pDevice->SetTexture(1, nullptr);
        pDevice->SetTexture(2, nullptr);
        ms_pStateBlock->Apply();
        pTarget->Release();
    }

    namespace
    {
        bool                    ms_bFxaaLoaded = false;
        bool                    ms_bFxaa = false;
        bool                    ms_bFxaaFailed = false;
        UINT                    ms_uiFxaaW = 0;
        UINT                    ms_uiFxaaH = 0;
        D3DFORMAT               ms_fxaaFormat = D3DFMT_UNKNOWN;
        DWORD                   ms_uiFxaaRetryAfter = 0;
        IDirect3DTexture9*      ms_pFxaaTex = nullptr;
        IDirect3DSurface9*      ms_pFxaaSurf = nullptr;
        IDirect3DStateBlock9*   ms_pFxaaState = nullptr;
        IDirect3DVertexShader9* ms_pFxaaVS = nullptr;
        IDirect3DPixelShader9*  ms_pFxaaPS = nullptr;
        IDirect3DDevice9*       ms_pFxaaDevice = nullptr;

        const char kFxaaSource[] =
            "sampler2D S : register(s0);\n"
            "float4 C0 : register(c0);\n"
            "float3 T(float2 uv)\n"
            "{\n"
            "    return tex2Dlod(S, float4(uv, 0, 0)).rgb;\n"
            "}\n"
            "float4 main(float2 ip : VPOS) : COLOR0\n"
            "{\n"
            "    float2 r = C0.xy;\n"
            "    float2 uv = (ip + 0.5) * r;\n"
            "    float3 cM = T(uv);\n"
            "    float3 L = float3(0.299, 0.587, 0.114);\n"
            "    float nw = dot(T(uv + float2(-1, -1) * r), L);\n"
            "    float ne = dot(T(uv + float2(1, -1) * r), L);\n"
            "    float sw = dot(T(uv + float2(-1, 1) * r), L);\n"
            "    float se = dot(T(uv + float2(1, 1) * r), L);\n"
            "    float m = dot(cM, L);\n"
            "    float lo = min(m, min(min(nw, ne), min(sw, se)));\n"
            "    float hi = max(m, max(max(nw, ne), max(sw, se)));\n"
            "    if (hi - lo < max(0.0312, hi * 0.125))\n"
            "        return float4(cM, 1);\n"
            "    float2 d = float2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));\n"
            "    float red = max((nw + ne + sw + se) * 0.03125, 0.0078125);\n"
            "    float rcpMin = 1.0 / (min(abs(d.x), abs(d.y)) + red);\n"
            "    d = clamp(d * rcpMin, -8.0, 8.0) * r;\n"
            "    float3 a = 0.5 * (T(uv + d * (1.0 / 3.0 - 0.5)) + T(uv + d * (2.0 / 3.0 - 0.5)));\n"
            "    float3 b = a * 0.5 + 0.25 * (T(uv - d * 0.5) + T(uv + d * 0.5));\n"
            "    float lb = dot(b, L);\n"
            "    return float4((lb < lo || lb > hi) ? a : b, 1);\n"
            "}\n";

        void ReleaseFxaaTextures()
        {
            SafeRelease(ms_pFxaaSurf);
            SafeRelease(ms_pFxaaTex);
            SafeRelease(ms_pFxaaState);
            ms_uiFxaaW = ms_uiFxaaH = 0;
        }

        void ReleaseFxaaShaders()
        {
            SafeRelease(ms_pFxaaVS);
            SafeRelease(ms_pFxaaPS);
            ms_pFxaaDevice = nullptr;
        }

        bool EnsureFxaa(IDirect3DDevice9* pDevice, UINT uiW, UINT uiH, D3DFORMAT format)
        {
            if (ms_pFxaaDevice && ms_pFxaaDevice != pDevice)
            {
                ReleaseFxaaShaders();
                ms_bFxaaFailed = false;
            }
            if (!ms_pFxaaVS || !ms_pFxaaPS)
            {
                if (ms_bFxaaFailed)
                    return false;
                D3DCAPS9 caps;
                if (FAILED(pDevice->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0))
                {
                    ms_bFxaaFailed = true;
                    return false;
                }
                LPD3DXBUFFER pVS = nullptr;
                bool         bOk = Compile(kVertexSource, sizeof(kVertexSource) - 1, "vs_3_0", pVS) &&
                           SUCCEEDED(pDevice->CreateVertexShader(static_cast<const DWORD*>(pVS->GetBufferPointer()), &ms_pFxaaVS));
                SafeRelease(pVS);
                bOk = bOk && CreatePS(pDevice, kFxaaSource, sizeof(kFxaaSource) - 1, ms_pFxaaPS);
                if (!bOk)
                {
                    ReleaseFxaaShaders();
                    ms_bFxaaFailed = true;
                    return false;
                }
                ms_pFxaaDevice = pDevice;
            }
            if (ms_pFxaaSurf && uiW == ms_uiFxaaW && uiH == ms_uiFxaaH && format == ms_fxaaFormat)
                return true;
            ReleaseFxaaTextures();
            if (ms_uiFxaaRetryAfter && GetTickCount32() < ms_uiFxaaRetryAfter)
                return false;
            const bool bOk = SUCCEEDED(pDevice->CreateTexture(uiW, uiH, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &ms_pFxaaTex, nullptr)) &&
                             SUCCEEDED(ms_pFxaaTex->GetSurfaceLevel(0, &ms_pFxaaSurf)) && SUCCEEDED(pDevice->CreateStateBlock(D3DSBT_ALL, &ms_pFxaaState));
            if (!bOk)
            {
                WriteDebugEvent(SString("WorldFxaa: resource creation failed %ux%u", uiW, uiH));
                ReleaseFxaaTextures();
                ms_uiFxaaRetryAfter = GetTickCount32() + 5000;
                return false;
            }
            ms_uiFxaaW = uiW;
            ms_uiFxaaH = uiH;
            ms_fxaaFormat = format;
            ms_uiFxaaRetryAfter = 0;
            return true;
        }
    }

    void RefreshFxaa()
    {
        ms_bFxaa = CVARS_GET_VALUE<bool>("cml_fxaa");
        ms_bFxaaLoaded = true;
        ms_bFxaaFailed = false;
        ms_uiFxaaRetryAfter = 0;
        if (!ms_bFxaa)
        {
            ReleaseFxaaTextures();
            ReleaseFxaaShaders();
        }
    }

    void ApplyFxaa(IDirect3DDevice9* pDevice)
    {
        if (!ms_bFxaaLoaded)
            RefreshFxaa();
        if (!ms_bFxaa || !pDevice)
            return;

        IDirect3DSurface9* pTarget = nullptr;
        if (FAILED(pDevice->GetRenderTarget(0, &pTarget)) || !pTarget)
            return;
        D3DSURFACE_DESC desc;
        if (FAILED(pTarget->GetDesc(&desc)) || desc.Width < 64 || desc.Height < 64 || !EnsureFxaa(pDevice, desc.Width, desc.Height, desc.Format) ||
            FAILED(ms_pFxaaState->Capture()) || FAILED(pDevice->StretchRect(pTarget, nullptr, ms_pFxaaSurf, nullptr, D3DTEXF_NONE)))
        {
            pTarget->Release();
            return;
        }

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
        SetSampler(pDevice, 0);
        pDevice->SetVertexShader(ms_pFxaaVS);
        pDevice->SetFVF(D3DFVF_XYZW);
        pDevice->SetTexture(0, ms_pFxaaTex);
        const float c[4] = {1.0f / ms_uiFxaaW, 1.0f / ms_uiFxaaH, 0, 0};
        DrawPass(pDevice, pTarget, ms_uiFxaaW, ms_uiFxaaH, ms_pFxaaPS, c, 1);
        pDevice->SetTexture(0, nullptr);
        ms_pFxaaState->Apply();
        pTarget->Release();
    }

    void ReleaseResources()
    {
        ReleaseTextures();
        ReleaseFxaaTextures();
    }
}
