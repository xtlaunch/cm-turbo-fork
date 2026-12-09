#pragma once

#include <d3d9.h>

namespace WorldUpscale
{
    extern bool g_bActive;
    extern bool g_bBound;

    void  SetMode(int iMode);
    int   GetMode();
    float GetScale(int iMode);

    bool Prepare(IDirect3DDevice9* pDevice, UINT uiFullWidth, UINT uiFullHeight, D3DFORMAT colorFormat, D3DFORMAT depthFormat);
    UINT GetWidth();
    UINT GetHeight();

    IDirect3DSurface9* GetWorldSurface();
    IDirect3DSurface9* GetOwnDepth();

    void Activate(IDirect3DDevice9* pDevice, IDirect3DSurface9* pSavedRenderTarget, IDirect3DSurface9* pSavedDepth, IDirect3DSurface9* pActiveDepth,
                  const D3DVIEWPORT9& fullViewport);
    void Deactivate();
    void Resolve(IDirect3DDevice9* pDevice, bool bDraw);
    void ReleaseResources();

    IDirect3DSurface9* MapRenderTarget(DWORD uiIndex, IDirect3DSurface9* pSurface);
    void               OnRenderTargetSet(DWORD uiIndex, IDirect3DSurface9* pSurface);
    IDirect3DSurface9* MapDepth(IDirect3DSurface9* pSurface);
    void               MapViewport(D3DVIEWPORT9& viewport);
    void               SetLogicalViewport(const D3DVIEWPORT9& viewport);
    bool               GetLogicalViewport(D3DVIEWPORT9& viewport);
    void               MapStretch(IDirect3DSurface9*& pSource, const RECT*& pSourceRect, IDirect3DSurface9*& pDest, const RECT*& pDestRect, RECT& srcTmp,
                                  RECT& dstTmp);

    void InstallIm2DHooks();
}
