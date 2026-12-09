#include "StdInc.h"
#include <d3d9.h>
#include <game/RenderWare.h>
#include <game/CGame.h>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

extern CGame* pGameInterface;

namespace
{
    using RwFrameGetLTM_t = RwMatrix*(__cdecl*)(void*);
    using AtomicEnumCB = RpAtomic*(__cdecl*)(RpAtomic*, void*);
    using ClumpForAllAtomics_t = RpClump*(__cdecl*)(RpClump*, AtomicEnumCB, void*);

    const auto RwFrameGetLTM = reinterpret_cast<RwFrameGetLTM_t>(0x7F0990);
    const auto ClumpForAllAtomics = reinterpret_cast<ClumpForAllAtomics_t>(0x749B70);
    RwCamera* SceneCamera() { return *reinterpret_cast<RwCamera**>(0xC17038 + 4); }

    CVector ToVector(const RwV3d& v) { return CVector(v.x, v.y, v.z); }

    struct SVehicleInfo
    {
        int          model = 0;
        float        distance = 0.0f;
        unsigned int atomics = 0, visible = 0, triangles = 0, draws = 0;
        std::unordered_set<RwTexture*> textures;
    };

    unsigned int TextureBytes(RwTexture* pTexture)
    {
        if (!pTexture || !pTexture->raster)
            return 0;
        auto* pD3D = static_cast<IDirect3DBaseTexture9*>(pTexture->raster->renderResource);
        if (!pD3D || pD3D->GetType() != D3DRTYPE_TEXTURE)
            return 0;
        D3DSURFACE_DESC desc;
        if (FAILED(static_cast<IDirect3DTexture9*>(pD3D)->GetLevelDesc(0, &desc)))
            return 0;
        float bpp = 4.0f;
        switch (desc.Format)
        {
            case D3DFMT_DXT1:
                bpp = 0.5f;
                break;
            case D3DFMT_DXT2:
            case D3DFMT_DXT3:
            case D3DFMT_DXT4:
            case D3DFMT_DXT5:
            case D3DFMT_A8:
            case D3DFMT_L8:
            case D3DFMT_P8:
                bpp = 1.0f;
                break;
            case D3DFMT_R5G6B5:
            case D3DFMT_A1R5G5B5:
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A4R4G4B4:
                bpp = 2.0f;
                break;
            default:
                break;
        }
        const float levels = pD3D->GetLevelCount() > 1 ? 4.0f / 3.0f : 1.0f;
        return static_cast<unsigned int>(desc.Width * desc.Height * bpp * levels);
    }

    RpAtomic* __cdecl CollectAtomic(RpAtomic* pAtomic, void* pData)
    {
        auto* info = static_cast<SVehicleInfo*>(pData);
        ++info->atomics;
        if (!(pAtomic->object.object.flags & 0x04))
            return pAtomic;
        ++info->visible;
        RpGeometry* g = pAtomic->geometry;
        if (!g)
            return pAtomic;
        info->triangles += std::max(0, g->triangles_size);
        if (g->unknown2)
            info->draws += *reinterpret_cast<const unsigned short*>(static_cast<const BYTE*>(g->unknown2) + 4);
        for (int i = 0; i < g->materials.entries; ++i)
            if (RpMaterial* m = g->materials.materials[i])
                if (m->texture)
                    info->textures.insert(m->texture);
        return pAtomic;
    }
}

SString CMultiplayerSA::GetVehicleStats()
{
    struct RawPool
    {
        BYTE* pObjects;
        BYTE* pByteMap;
        int   iSize;
    };
    const RawPool* pPool = *reinterpret_cast<RawPool* const*>(0xB74494);
    if (!pPool || !pPool->pObjects)
        return "Brak puli pojazdów.";

    RwCamera* pCamera = SceneCamera();
    CVector   camera = pCamera && pCamera->object.object.parent ? ToVector(RwFrameGetLTM(pCamera->object.object.parent)->pos) : CVector();

    std::vector<SVehicleInfo>      list;
    std::unordered_set<RwTexture*> allTextures;
    unsigned int                   totalTriangles = 0, totalDraws = 0, totalAtomics = 0, streamed = 0;
    for (int i = 0; i < pPool->iSize; ++i)
    {
        if (pPool->pByteMap[i] & 0x80)
            continue;
        auto* pEntity = reinterpret_cast<CEntitySAInterface*>(pPool->pObjects + i * 2584);
        if (!pEntity->m_pRwObject || !pEntity->m_pRwObject->object.parent)
            continue;
        ++streamed;
        SVehicleInfo info;
        info.model = pEntity->m_nModelIndex;
        info.distance = (ToVector(RwFrameGetLTM(pEntity->m_pRwObject->object.parent)->pos) - camera).Length();
        ClumpForAllAtomics(pEntity->m_pRwObject, CollectAtomic, &info);
        totalTriangles += info.triangles;
        totalDraws += info.draws;
        totalAtomics += info.visible;
        allTextures.insert(info.textures.begin(), info.textures.end());
        list.push_back(std::move(info));
    }

    std::sort(list.begin(), list.end(), [](const SVehicleInfo& a, const SVehicleInfo& b) { return a.draws > b.draws; });
    unsigned int textureBytes = 0;
    for (RwTexture* pTexture : allTextures)
        textureBytes += TextureBytes(pTexture);

    SString out("Pojazdy w zasiegu: %u, czesci: %u, trojkaty: %u, rysowania: %u, tekstury: %.1f MB\n", streamed, totalAtomics, totalTriangles, totalDraws,
                textureBytes / 1048576.0f);
    out += SString("Scalone materialy od startu: %u\n", pGameInterface->GetVehicleMaterialMergeCount());
    const size_t shown = std::min<size_t>(list.size(), 12);
    for (size_t i = 0; i < shown; ++i)
    {
        const SVehicleInfo& v = list[i];
        unsigned int        bytes = 0;
        for (RwTexture* pTexture : v.textures)
            bytes += TextureBytes(pTexture);
        out += SString("model %d, %.0f m, czesci %u z %u, trojkaty %u, rysowania %u, tekstury %.1f MB\n", v.model, v.distance, v.visible, v.atomics, v.triangles,
                       v.draws, bytes / 1048576.0f);
    }
    return out;
}
