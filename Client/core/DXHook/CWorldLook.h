#pragma once

struct IDirect3DDevice9;

namespace WorldLook
{
    void Refresh();
    void Apply(IDirect3DDevice9* pDevice);
    void ReleaseResources();
    void RefreshFxaa();
    void ApplyFxaa(IDirect3DDevice9* pDevice);
}
