/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        game_sa/CRenderWareSA.cpp
 *  PURPOSE:     RenderWare mapping to Grand Theft Auto: San Andreas
 *               and miscellaneous rendering functions
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *  RenderWare is © Criterion Software
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CDffCheck.h"
#include "CVideoMemory.h"
#include <algorithm>
#include <climits>
#include <memory>
#include <vector>
#include <CMatrix.h>
#include <core/CCoreInterface.h>
#define RWFUNC_IMPLEMENT
#include <game/RenderWareD3D.h>
#include "CColModelSA.h"
#include "CFileLoaderSA.h"
#include "CAnimManagerSA.h"
#include "CModelInfoSA.h"
#include "CGameSA.h"
#include "CRenderWareSA.h"
#include "CRenderWareSA.ShaderMatching.h"
#include "gamesa_renderware.h"
#include "gamesa_renderware.hpp"

extern CCoreInterface* g_pCore;
extern CGameSA*        pGame;

// RwFrameForAllObjects struct and callback used to replace dynamic vehicle parts
struct SReplaceParts
{
    const char*        szName;                    // name of the part you want to replace (e.g. 'door_lf' or 'door_rf')
    unsigned char      ucIndex;                   // index counter for internal usage (0 is the 'ok' part model, 1 is the 'dam' part model)
    RpAtomicContainer* pReplacements;             // replacement atomics
    unsigned int       uiReplacements;            // number of replacements
};
static RwObject* ReplacePartsCB(RwObject* object, SReplaceParts* data)
{
    RpAtomic* Atomic = (RpAtomic*)object;
    char      szAtomicName[16] = {0};

    // iterate through our loaded atomics
    for (unsigned int i = 0; i < data->uiReplacements; i++)
    {
        // get the correct atomic name based on the object # in our parent frame
        if (data->ucIndex == 0)
            snprintf(&szAtomicName[0], 16, "%s_ok", data->szName);
        else
            snprintf(&szAtomicName[0], 16, "%s_dam", data->szName);

        // see if we have such an atomic in our replacement atomics array
        if (strncmp(&data->pReplacements[i].szName[0], &szAtomicName[0], 16) == 0)
        {
            // if so, override the geometry
            RpAtomicSetGeometry(Atomic, data->pReplacements[i].atomic->geometry, 0);

            // and copy the matrices
            RwFrameCopyMatrix(RpGetFrame(Atomic), RpGetFrame(data->pReplacements[i].atomic));

            object = (RwObject*)data->pReplacements[i].atomic;
            data->ucIndex++;
        }
    }

    return object;
}

// RpClumpForAllAtomics callback used to add atomics to a vehicle
static bool AddAllAtomicsCB(RpAtomic* atomic, void* pClump)
{
    RpClump* data = reinterpret_cast<RpClump*>(pClump);
    RwFrame* pFrame = RpGetFrame(data);

    // add the atomic to the frame
    RpAtomicSetFrame(atomic, pFrame);
    RpClumpAddAtomic(data, atomic);

    return true;
}

// RpClumpForAllAtomics struct and callback used to replace all wheels with a given wheel model
struct SReplaceWheels
{
    const char*        szName;                    // name of the new wheel model
    RpClump*           pClump;                    // the vehicle's clump
    RpAtomicContainer* pReplacements;             // replacement atomics
    unsigned int       uiReplacements;            // number of replacements
};
static bool ReplaceWheelsCB(RpAtomic* atomic, void* pData)
{
    SReplaceWheels* data = reinterpret_cast<SReplaceWheels*>(pData);
    RwFrame*        Frame = RpGetFrame(atomic);

    // find our wheel atomics
    if (strncmp(&Frame->szName[0], "wheel_lf_dummy", 16) == 0 || strncmp(&Frame->szName[0], "wheel_rf_dummy", 16) == 0 ||
        strncmp(&Frame->szName[0], "wheel_lm_dummy", 16) == 0 || strncmp(&Frame->szName[0], "wheel_rm_dummy", 16) == 0 ||
        strncmp(&Frame->szName[0], "wheel_lb_dummy", 16) == 0 || strncmp(&Frame->szName[0], "wheel_rb_dummy", 16) == 0)
    {
        // find a replacement atomic
        for (unsigned int i = 0; i < data->uiReplacements; i++)
        {
            // see if it's name is equal to the specified wheel
            if (strncmp(&data->pReplacements[i].szName[0], data->szName, 16) == 0)
            {
                // clone our wheel atomic
                RpAtomic* WheelAtomic = RpAtomicClone(data->pReplacements[i].atomic);
                RpAtomicSetFrame(WheelAtomic, Frame);

                // add it to the clump
                RpClumpAddAtomic(data->pClump, WheelAtomic);

                // delete the current atomic
                RpClumpRemoveAtomic(data->pClump, atomic);
            }
        }
    }

    return true;
}

// RpClumpForAllAtomics struct and callback used to replace all atomics for a vehicle
struct SReplaceAll
{
    RpClump*           pClump;                    // the vehicle's clump
    RpAtomicContainer* pReplacements;             // replacement atomics
    unsigned int       uiReplacements;            // number of replacements
};
static bool ReplaceAllCB(RpAtomic* atomic, void* pData)
{
    SReplaceAll* data = reinterpret_cast<SReplaceAll*>(pData);
    RwFrame*     Frame = RpGetFrame(atomic);
    if (Frame == NULL)
        return true;

    // find a replacement atomic
    for (unsigned int i = 0; i < data->uiReplacements; i++)
    {
        // see if we can find an atomic with the same name
        if (strncmp(&data->pReplacements[i].szName[0], &Frame->szName[0], 16) == 0)
        {
            // copy the matrices
            RwFrameCopyMatrix(RpGetFrame(atomic), RpGetFrame(data->pReplacements[i].atomic));

            // set the new atomic's frame to the current one
            RpAtomicSetFrame(data->pReplacements[i].atomic, Frame);

            // override all engine and material related callbacks and pointers
            data->pReplacements[i].atomic->renderCallback = atomic->renderCallback;
            data->pReplacements[i].atomic->frame = atomic->frame;
            data->pReplacements[i].atomic->render = atomic->render;
            data->pReplacements[i].atomic->interpolator = atomic->interpolator;
            data->pReplacements[i].atomic->info = atomic->info;

            // add the new atomic to the vehicle clump
            RpClumpAddAtomic(data->pClump, data->pReplacements[i].atomic);

            // remove the current atomic
            RpClumpRemoveAtomic(data->pClump, atomic);
        }
    }

    return true;
}

// RpClumpForAllAtomics struct and callback used to load the atomics from a specific clump into a container
struct SLoadAtomics
{
    RpAtomicContainer* pReplacements;             // replacement atomics
    unsigned int       uiReplacements;            // number of replacements
};
static bool LoadAtomicsCB(RpAtomic* atomic, void* pData)
{
    SLoadAtomics* data = reinterpret_cast<SLoadAtomics*>(pData);
    RwFrame*      Frame = RpGetFrame(atomic);

    // add the atomic to the container
    data->pReplacements[data->uiReplacements].atomic = atomic;
    strncpy(&data->pReplacements[data->uiReplacements].szName[0], &Frame->szName[0], 16);

    // and increment the counter
    data->uiReplacements++;

    return true;
}

/////////////////////////////////////////////////////////////////////////////
//
//  CRenderWareSA
//
//
/////////////////////////////////////////////////////////////////////////////
CRenderWareSA::CRenderWareSA()
{
    InitRwFunctions();

    InitTextureWatchHooks();
    m_pMatchChannelManager = new CMatchChannelManager();
    m_iRenderingEntityType = TYPE_MASK_WORLD;
    m_GTAVertexShadersDisabledTimer.SetMaxIncrement(1000, true);
    m_bGTAVertexShadersEnabled = true;
}

CRenderWareSA::~CRenderWareSA()
{
    SAFE_DELETE(m_pMatchChannelManager);
}

// Reads and parses a TXD file specified by a path (szTXD)
RwTexDictionary* CRenderWareSA::ReadTXD(const SString& strFilename, const SString& buffer)
{
    if (!MakeRoomForLoad())
        return NULL;

    // open the stream
    RwStream* streamTexture;
    RwBuffer  streamBuffer;
    if (!buffer.empty())
    {
        streamBuffer.ptr = (void*)buffer.data();
        streamBuffer.size = buffer.size();
        streamTexture = RwStreamOpen(STREAM_TYPE_BUFFER, STREAM_MODE_READ, &streamBuffer);
    }
    else
        streamTexture = RwStreamOpen(STREAM_TYPE_FILENAME, STREAM_MODE_READ, *strFilename);

    // check for errors
    if (streamTexture == NULL)
        return NULL;

    // TXD header id: 0x16
    // find our txd chunk (dff loads textures, so correct loading order is: txd, dff)
    if (RwStreamFindChunk(streamTexture, 0x16, NULL, NULL) == false)
    {
        RwStreamClose(streamTexture, NULL);
        return NULL;
    }

    // read the texture dictionary from our model (txd)
    RwTexDictionary* pTex = RwTexDictionaryGtaStreamRead(streamTexture);

    // close the stream
    RwStreamClose(streamTexture, NULL);

    ScriptAddedTxd(pTex);

    return pTex;
}

// Reads and parses a DFF file specified by a path (szDFF) into a CModelInfo identified by the object id (usModelID)
// bLoadEmbeddedCollisions should be true for vehicles
// Any custom TXD should be imported before this call
namespace
{
    class CModelCollisionKeeper
    {
    public:
        CModelCollisionKeeper(unsigned short usModelID, CBaseModelInfoSAInterface* pInterface) : m_usModelID(usModelID), m_pInterface(pInterface)
        {
            m_pOldCol = pInterface->pColModel;
            m_usOldOwned = pInterface->usFlags & OWNS_COL;
            pInterface->pColModel = nullptr;
            pInterface->usFlags &= ~OWNS_COL;
        }

        ~CModelCollisionKeeper()
        {
            CColModelSAInterface* pNewCol = m_pInterface->pColModel;
            if (!pNewCol)
            {
                m_pInterface->pColModel = m_pOldCol;
                m_pInterface->usFlags = (m_pInterface->usFlags & ~OWNS_COL) | m_usOldOwned;
                return;
            }
            if (!m_pOldCol || m_pOldCol == pNewCol || !m_usOldOwned || IsShared())
                return;
            const unsigned short usNewFlags = m_pInterface->usFlags;
            m_pInterface->pColModel = m_pOldCol;
            m_pInterface->usFlags |= OWNS_COL;
            ((void(__thiscall*)(CBaseModelInfoSAInterface*))0x4C4C40)(m_pInterface);
            m_pInterface->pColModel = pNewCol;
            m_pInterface->usFlags = usNewFlags;
        }

    private:
        static constexpr unsigned short OWNS_COL = 0x80;

        bool IsShared() const
        {
            CModelInfo* pModelInfo = pGame->GetModelInfo(m_usModelID);
            if (!pModelInfo)
                return true;
            const unsigned int uiParent = pModelInfo->GetParentID();
            if (!uiParent || uiParent == m_usModelID)
                return false;
            auto* pParent = ((CBaseModelInfoSAInterface**)ARRAY_ModelInfo)[uiParent];
            return pParent && pParent->pColModel == m_pOldCol;
        }

        unsigned short             m_usModelID;
        CBaseModelInfoSAInterface* m_pInterface;
        CColModelSAInterface*      m_pOldCol;
        unsigned short             m_usOldOwned;
    };
}

namespace
{
    bool         ms_bMergeVehicleMaterials = false;
    unsigned int ms_uiMergedVehicleMaterials = 0;

    bool SameEnvData(const BYTE* a, const BYTE* b)
    {
        if (!a || !b)
            return a == b;
        return !memcmp(a, b, 5) && *reinterpret_cast<const DWORD*>(a + 8) == *reinterpret_cast<const DWORD*>(b + 8);
    }

    bool SameSpecData(const BYTE* a, const BYTE* b)
    {
        if (!a || !b)
            return a == b;
        return !memcmp(a, b, 8);
    }

    bool SameMaterial(const RpMaterial* a, const RpMaterial* b)
    {
        if (a->texture != b->texture || memcmp(&a->color, &b->color, sizeof(a->color)) || a->render != b->render ||
            memcmp(&a->lighting, &b->lighting, sizeof(a->lighting)))
            return false;
        const int  size = *reinterpret_cast<const int*>(0x8D62A4);
        const int  envOffset = *reinterpret_cast<const int*>(0x8D12C4);
        const int  specOffset = *reinterpret_cast<const int*>(0x8D12CC);
        const auto pa = reinterpret_cast<const BYTE*>(a);
        const auto pb = reinterpret_cast<const BYTE*>(b);
        for (int offset = sizeof(RpMaterial); offset + 4 <= size; offset += 4)
        {
            const BYTE* va = *reinterpret_cast<BYTE* const*>(pa + offset);
            const BYTE* vb = *reinterpret_cast<BYTE* const*>(pb + offset);
            if (offset == envOffset ? !SameEnvData(va, vb) : offset == specOffset ? !SameSpecData(va, vb) : va != vb)
                return false;
        }
        return true;
    }

    RpAtomic* MergeAtomicMaterials(RpAtomic* atomic, void*)
    {
        RpGeometry* geometry = atomic->geometry;
        if (!geometry || !geometry->triangles || geometry->triangles_size <= 0 || geometry->materials.entries < 2)
            return atomic;
        const int        count = geometry->materials.entries;
        std::vector<int> remap(count);
        unsigned int     merged = 0;
        for (int i = 0; i < count; ++i)
        {
            remap[i] = i;
            RpMaterial* material = geometry->materials.materials[i];
            for (int j = 0; material && j < i; ++j)
            {
                if (remap[j] == j && geometry->materials.materials[j] && SameMaterial(material, geometry->materials.materials[j]))
                {
                    remap[i] = j;
                    ++merged;
                    break;
                }
            }
        }
        if (!merged)
            return atomic;
        geometry->flags &= ~1u;
        RpGeometryLock(geometry, 1);
        for (int i = 0; i < geometry->triangles_size; ++i)
        {
            unsigned short& id = geometry->triangles[i].materialId;
            if (id < count)
                id = static_cast<unsigned short>(remap[id]);
        }
        RpGeometryUnlock(geometry);
        ms_uiMergedVehicleMaterials += merged;
        return atomic;
    }
}

void CRenderWareSA::SetVehicleMaterialMerge(bool bEnabled)
{
    ms_bMergeVehicleMaterials = bEnabled;
}

unsigned int CRenderWareSA::GetVehicleMaterialMergeCount()
{
    return ms_uiMergedVehicleMaterials;
}

namespace
{
    int FilterModelFault(DWORD dwCode)
    {
        switch (dwCode)
        {
            case EXCEPTION_ACCESS_VIOLATION:
            case EXCEPTION_INT_DIVIDE_BY_ZERO:
            case EXCEPTION_INT_OVERFLOW:
                return EXCEPTION_EXECUTE_HANDLER;
            default:
                return EXCEPTION_CONTINUE_SEARCH;
        }
    }

    RpClump* ReadClumpGuarded(RwStream* pStream, bool& bFault)
    {
        __try
        {
            return RpClumpStreamRead(pStream);
        }
        __except (FilterModelFault(GetExceptionCode()))
        {
            bFault = true;
            return nullptr;
        }
    }
}

RpClump* CRenderWareSA::ReadDFF(const SString& strFilename, const SString& buffer, unsigned short usModelID, bool bLoadEmbeddedCollisions)
{
    if (!MakeRoomForLoad())
        return NULL;

    SString        strFileData;
    const SString* pData = &buffer;
    if (buffer.empty() && FileLoad(std::nothrow, strFilename, strFileData))
        pData = &strFileData;

    if (const char* szDamage = DffCheck::FindDamage(pData->data(), pData->size()))
    {
        m_strLastLoadError = SString("the DFF is damaged: %s", szDamage);
        return NULL;
    }

    // Set correct TXD as materials are processed at the same time
    if (usModelID != 0)
    {
        unsigned short usTxdId = ((CBaseModelInfoSAInterface**)ARRAY_ModelInfo)[usModelID]->usTextureDictionary;
        SetTextureDict(usTxdId);
    }

    // open the stream
    RwStream* streamModel;
    RwBuffer  streamBuffer;
    if (!pData->empty())
    {
        streamBuffer.ptr = (void*)pData->data();
        streamBuffer.size = pData->size();
        streamModel = RwStreamOpen(STREAM_TYPE_BUFFER, STREAM_MODE_READ, &streamBuffer);
    }
    else
        streamModel = RwStreamOpen(STREAM_TYPE_FILENAME, STREAM_MODE_READ, *strFilename);

    // get the modelinfo array
    DWORD* pPool = (DWORD*)ARRAY_ModelInfo;

    // check for errors
    if (streamModel == NULL)
        return NULL;

    // DFF header id: 0x10
    // find our dff chunk
    if (RwStreamFindChunk(streamModel, 0x10, NULL, NULL) == false)
    {
        RwStreamClose(streamModel, NULL);
        return NULL;
    }

    auto* pModelInfoInterface = reinterpret_cast<CBaseModelInfoSAInterface*>(pPool[usModelID]);
    if (bLoadEmbeddedCollisions && !pModelInfoInterface)
    {
        RwStreamClose(streamModel, NULL);
        return NULL;
    }

    std::unique_ptr<CModelCollisionKeeper> keeper;
    if (bLoadEmbeddedCollisions)
    {
        keeper = std::make_unique<CModelCollisionKeeper>(usModelID, pModelInfoInterface);
        RpPrtStdGlobalDataSetStreamEmbedded((void*)pModelInfoInterface);
        ((void(__cdecl*)())0x4C75A0)();
    }

    bool     bFault = false;
    RpClump* pClump = ReadClumpGuarded(streamModel, bFault);
    if (bFault)
        m_strLastLoadError = "the DFF is damaged: it cannot be read";

    if (bLoadEmbeddedCollisions)
    {
        RpPrtStdGlobalDataSetStreamEmbedded(NULL);
        ((void(__cdecl*)())0x4C75C0)();
        keeper.reset();
        if (pClump && ms_bMergeVehicleMaterials)
            RpClumpForAllAtomics(pClump, reinterpret_cast<RpClumpForAllAtomicsCB_t>(MergeAtomicMaterials), nullptr);
    }

    // close the stream
    RwStreamClose(streamModel, NULL);

    return pClump;
}

//
// Returns list of atomics inside a clump
//
void CRenderWareSA::GetClumpAtomicList(RpClump* pClump, std::vector<RpAtomic*>& outAtomicList)
{
    RpClumpForAllAtomics(
        pClump,
        [](RpAtomic* pAtomic, void* pData) {
            reinterpret_cast<std::vector<RpAtomic*>*>(pData)->push_back(pAtomic);
            return true;
        },
        &outAtomicList);
}

//
// Returns true if the clump geometry sort of matches
//
// ClumpA vs ClumpB(or)AtomicB
//
bool CRenderWareSA::DoContainTheSameGeometry(RpClump* pClumpA, RpClump* pClumpB, RpAtomic* pAtomicB)
{
    // Fast check if comparing one atomic
    if (pAtomicB)
    {
        RpGeometry* pGeometryA = ((RpAtomic*)((pClumpA->atomics.root.next) - 0x8))->geometry;
        RpGeometry* pGeometryB = pAtomicB->geometry;
        return pGeometryA == pGeometryB;
    }

    // Get atomic list from both sides
    std::vector<RpAtomic*> atomicListA;
    std::vector<RpAtomic*> atomicListB;
    GetClumpAtomicList(pClumpA, atomicListA);
    if (pClumpB)
        GetClumpAtomicList(pClumpB, atomicListB);
    if (pAtomicB)
        atomicListB.push_back(pAtomicB);

    // Count geometries that exist in both sides
    std::set<RpGeometry*> geometryListA;
    for (uint i = 0; i < atomicListA.size(); i++)
        MapInsert(geometryListA, atomicListA[i]->geometry);

    uint uiInBoth = 0;
    for (uint i = 0; i < atomicListB.size(); i++)
        if (MapContains(geometryListA, atomicListB[i]->geometry))
            uiInBoth++;

    // If less than 50% match then assume it is not the same
    if (uiInBoth * 2 < atomicListB.size() || atomicListB.size() == 0)
        return false;

    return true;
}

// Replaces a vehicle/weapon/ped model
bool CRenderWareSA::ReplaceModel(RpClump* pNew, unsigned short usModelID, DWORD dwSetClumpFunction)
{
    auto CVehicleModelInfo_CVehicleStructure_Destructor = (void(__thiscall*)(CVehicleModelVisualInfoSAInterface * pThis))0x4C7410;
    auto CVehicleModelInfo_CVehicleStructure_release = (void(__cdecl*)(CVehicleModelVisualInfoSAInterface * pThis))0x4C9580;
    auto CBaseModelInfo_SetClump = (void(__thiscall*)(CBaseModelInfoSAInterface * pThis, RpClump * clump)) dwSetClumpFunction;

    CModelInfo* pModelInfo = pGame->GetModelInfo(usModelID);
    if (pModelInfo)
    {
        RpClump* pOldClump = (RpClump*)pModelInfo->GetRwObject();
        if (pOldClump != pNew && !DoContainTheSameGeometry(pNew, pOldClump, NULL))
        {
            if (pModelInfo->IsVehicle())
            {
                pModelInfo->ResetSupportedUpgrades();
            }

            // Make new clump container for the model geometry
            // Clone twice as the geometry render order seems to be reversed each time it is cloned.
            RpClump* pTemp = RpClumpClone(pNew);
            RpClump* pNewClone = RpClumpClone(pTemp);
            RpClumpDestroy(pTemp);

            // Calling CVehicleModelInfo::SetClump() allocates a new CVehicleStructure.
            // So let's delete the old one first to avoid CPool<CVehicleStructure> depletion.
            if (dwSetClumpFunction == FUNC_LoadVehicleModel)
            {
                auto pVehicleModelInfoInterface = (CVehicleModelInfoSAInterface*)pModelInfo->GetInterface();
                if (pVehicleModelInfoInterface->pVisualInfo)
                {
                    auto pVisualInfo = pVehicleModelInfoInterface->pVisualInfo;
                    CVehicleModelInfo_CVehicleStructure_Destructor(pVisualInfo);
                    CVehicleModelInfo_CVehicleStructure_release(pVisualInfo);
                    pVehicleModelInfoInterface->pVisualInfo = nullptr;
                }
            }

            CBaseModelInfoSAInterface* pModelInfoInterface = pModelInfo->GetInterface();
            CBaseModelInfo_SetClump(pModelInfoInterface, pNewClone);
            RpClumpDestroy(pOldClump);

            CTxdStore_RemoveRef(pModelInfoInterface->usTextureDictionary);

            const uint uiAnimFileIndex = static_cast<CModelInfoSA*>(pModelInfo)->GetAnimFileIndex();
            if (uiAnimFileIndex != 0xffffffff)
                pGame->GetAnimManager()->RemoveAnimBlockRef(uiAnimFileIndex);
        }
    }

    return true;
}

// Replaces a vehicle model
bool CRenderWareSA::ReplaceVehicleModel(RpClump* pNew, unsigned short usModelID)
{
    return ReplaceModel(pNew, usModelID, FUNC_LoadVehicleModel);
}

// Replaces a weapon model
bool CRenderWareSA::ReplaceWeaponModel(RpClump* pNew, unsigned short usModelID)
{
    return ReplaceModel(pNew, usModelID, FUNC_LoadWeaponModel);
}

// Replaces a ped model
bool CRenderWareSA::ReplacePedModel(RpClump* pNew, unsigned short usModelID)
{
    // NOTE(botder): The game logic requires the animation hierarchy to be present (read: it's not a corrupt model),
    // otherwise it will crash (offset 0x3c51a8).
    if (!GetAnimHierarchyFromClump(pNew))
    {
        LogEvent(851, "Model not replaced", "CRenderWareSA::ReplacePedModel", SString("No anim hierarchy for ped model:%d", usModelID), 5421);
        return false;
    }

    return ReplaceModel(pNew, usModelID, FUNC_LoadPedModel);
}

// Reads and parses a COL3 file
namespace
{
    struct SFaceGroup
    {
        float          min[3];
        float          max[3];
        unsigned short first;
        unsigned short last;
    };
    static_assert(sizeof(SFaceGroup) == 28, "Invalid size for SFaceGroup");

    struct SFace
    {
        unsigned short index[3];
        unsigned char  material;
        unsigned char  light;
    };
    static_assert(sizeof(SFace) == 8, "Invalid size for SFace");

    constexpr DWORD COL_STRUCT_START = 0x1C;
    constexpr DWORD COL_FLAG_FACE_GROUPS = 8;
    constexpr int   COL_GROUP_MIN_FACES = 64;
    constexpr int   COL_GROUP_SIZE = 32;

    class CColFaceGrouper
    {
    public:
        static bool Build(const unsigned char* pData, DWORD dwSize, DWORD dwHeaderSize, std::vector<unsigned char>& out)
        {
            if (dwSize < dwHeaderSize)
                return false;
            const int   iFaces = *reinterpret_cast<const unsigned short*>(pData + 0x2C);
            const DWORD dwFlags = *reinterpret_cast<const DWORD*>(pData + 0x30);
            const DWORD dwVertices = *reinterpret_cast<const DWORD*>(pData + 0x40);
            const DWORD dwFaces = *reinterpret_cast<const DWORD*>(pData + 0x44);
            if (iFaces < COL_GROUP_MIN_FACES || iFaces > 32767 || (dwFlags & COL_FLAG_FACE_GROUPS) || dwVertices < COL_STRUCT_START || dwFaces < COL_STRUCT_START)
                return false;
            const DWORD dwVertexStart = dwVertices - COL_STRUCT_START;
            const DWORD dwFaceStart = dwFaces - COL_STRUCT_START;
            if (dwVertexStart < dwHeaderSize || dwFaceStart < dwHeaderSize || dwFaceStart > dwSize || dwSize - dwFaceStart < iFaces * sizeof(SFace) || dwVertexStart > dwSize)
                return false;

            CColFaceGrouper grouper;
            grouper.m_pVertices = reinterpret_cast<const short*>(pData + dwVertexStart);
            const DWORD dwMaxVertices = (dwSize - dwVertexStart) / 6;
            const auto* pFaces = reinterpret_cast<const SFace*>(pData + dwFaceStart);
            for (int i = 0; i < iFaces; ++i)
                for (unsigned short index : pFaces[i].index)
                    if (index >= dwMaxVertices)
                        return false;
            grouper.m_Faces.assign(pFaces, pFaces + iFaces);
            grouper.Split(0, iFaces);

            const DWORD dwFacesEnd = dwFaceStart + iFaces * sizeof(SFace);
            out.assign(pData, pData + (dwFacesEnd == dwSize ? dwFaceStart : dwSize));
            out.resize((out.size() + 3) & ~3u);
            const DWORD dwGroups = static_cast<DWORD>(grouper.m_Groups.size());
            for (auto it = grouper.m_Groups.rbegin(); it != grouper.m_Groups.rend(); ++it)
                Append(out, &*it, sizeof(SFaceGroup));
            Append(out, &dwGroups, sizeof(dwGroups));
            *reinterpret_cast<DWORD*>(&out[0x44]) = static_cast<DWORD>(out.size()) + COL_STRUCT_START;
            *reinterpret_cast<DWORD*>(&out[0x30]) = dwFlags | COL_FLAG_FACE_GROUPS;
            Append(out, grouper.m_Faces.data(), iFaces * sizeof(SFace));
            return true;
        }

    private:
        static void Append(std::vector<unsigned char>& out, const void* pSource, size_t size)
        {
            const auto* pBytes = static_cast<const unsigned char*>(pSource);
            out.insert(out.end(), pBytes, pBytes + size);
        }

        void Split(int iFirst, int iEnd)
        {
            int lo[3] = {INT_MAX, INT_MAX, INT_MAX}, hi[3] = {INT_MIN, INT_MIN, INT_MIN};
            int cLo[3] = {INT_MAX, INT_MAX, INT_MAX}, cHi[3] = {INT_MIN, INT_MIN, INT_MIN};
            for (int i = iFirst; i < iEnd; ++i)
            {
                for (int a = 0; a < 3; ++a)
                {
                    const int iCentre = Centre(m_Faces[i], a);
                    cLo[a] = std::min(cLo[a], iCentre);
                    cHi[a] = std::max(cHi[a], iCentre);
                    for (unsigned short index : m_Faces[i].index)
                    {
                        const int iValue = m_pVertices[index * 3 + a];
                        lo[a] = std::min(lo[a], iValue);
                        hi[a] = std::max(hi[a], iValue);
                    }
                }
            }
            if (iEnd - iFirst <= COL_GROUP_SIZE)
            {
                SFaceGroup group;
                for (int a = 0; a < 3; ++a)
                {
                    group.min[a] = lo[a] / 128.0f - 0.02f;
                    group.max[a] = hi[a] / 128.0f + 0.02f;
                }
                group.first = static_cast<unsigned short>(iFirst);
                group.last = static_cast<unsigned short>(iEnd - 1);
                m_Groups.push_back(group);
                return;
            }
            int axis = 0;
            for (int a = 1; a < 3; ++a)
                if (cHi[a] - cLo[a] > cHi[axis] - cLo[axis])
                    axis = a;
            const int iMiddle = iFirst + (iEnd - iFirst) / 2;
            std::nth_element(m_Faces.begin() + iFirst, m_Faces.begin() + iMiddle, m_Faces.begin() + iEnd,
                             [&](const SFace& a, const SFace& b) { return Centre(a, axis) < Centre(b, axis); });
            Split(iFirst, iMiddle);
            Split(iMiddle, iEnd);
        }

        int Centre(const SFace& face, int axis) const
        {
            return m_pVertices[face.index[0] * 3 + axis] + m_pVertices[face.index[1] * 3 + axis] + m_pVertices[face.index[2] * 3 + axis];
        }

        const short*            m_pVertices = nullptr;
        std::vector<SFace>      m_Faces;
        std::vector<SFaceGroup> m_Groups;
    };
}

namespace
{
    template <class T>
    bool ColRead(const unsigned char* pData, DWORD dwSize, DWORD dwAt, T& out)
    {
        if (dwAt > dwSize || dwSize - dwAt < sizeof(T))
            return false;
        memcpy(&out, pData + dwAt, sizeof(T));
        return true;
    }

    bool ColSpan(DWORD dwSize, DWORD dwOffset, uint64_t uiBytes, DWORD& dwStart)
    {
        if (uiBytes == 0)
            return true;
        if (dwOffset < COL_STRUCT_START)
            return false;
        dwStart = dwOffset - COL_STRUCT_START;
        return dwStart <= dwSize && uiBytes <= dwSize - dwStart;
    }

    const char* ColFacesDamage(const unsigned char* pData, DWORD dwSize, DWORD dwFaceOffset, DWORD dwFaces, DWORD dwVertexOffset)
    {
        if (dwFaces == 0)
            return nullptr;
        DWORD dwFaceStart = 0, dwVertexStart = 0;
        if (!ColSpan(dwSize, dwFaceOffset, uint64_t(dwFaces) * sizeof(SFace), dwFaceStart))
            return "faces outside the file";
        if (!ColSpan(dwSize, dwVertexOffset, 6, dwVertexStart))
            return "vertices outside the file";
        const DWORD dwMaxVertices = (dwSize - dwVertexStart) / 6;
        for (DWORD i = 0; i < dwFaces; ++i)
        {
            SFace face;
            memcpy(&face, pData + dwFaceStart + i * sizeof(SFace), sizeof(SFace));
            for (unsigned short index : face.index)
                if (index >= dwMaxVertices)
                    return "face points to a missing vertex";
        }
        return nullptr;
    }

    const char* ColDamage(const unsigned char* pData, DWORD dwSize, char cVersion)
    {
        if (cVersion == 'L')
        {
            DWORD dwAt = 40, dwCount = 0;
            const DWORD dwItem[2] = {20, 28};
            for (int iPart = 0; iPart < 3; ++iPart)
            {
                if (!ColRead(pData, dwSize, dwAt, dwCount))
                    return "file ends too early";
                dwAt += 4;
                const uint64_t uiBytes = uint64_t(dwCount) * (iPart == 0 ? dwItem[0] : iPart == 1 ? 0 : dwItem[1]);
                if (uiBytes > dwSize - dwAt)
                    return "list longer than the file";
                dwAt += static_cast<DWORD>(uiBytes);
            }
            DWORD dwVertices = 0, dwFaces = 0;
            if (!ColRead(pData, dwSize, dwAt, dwVertices) || uint64_t(dwVertices) * 12 > dwSize - dwAt - 4)
                return "vertex list longer than the file";
            dwAt += 4 + dwVertices * 12;
            if (!ColRead(pData, dwSize, dwAt, dwFaces) || uint64_t(dwFaces) * 16 > dwSize - dwAt - 4)
                return "face list longer than the file";
            dwAt += 4;
            for (DWORD i = 0; i < dwFaces; ++i)
            {
                DWORD index[3];
                memcpy(index, pData + dwAt + i * 16, sizeof(index));
                if (index[0] >= dwVertices || index[1] >= dwVertices || index[2] >= dwVertices)
                    return "face points to a missing vertex";
            }
            return nullptr;
        }
        unsigned short usSpheres = 0, usBoxes = 0, usFaces = 0;
        unsigned char  ucLines = 0;
        DWORD          dwFlags = 0, dwSpheres = 0, dwBoxes = 0, dwLines = 0, dwVertices = 0, dwFaces = 0, dwStart = 0;
        if (!ColRead(pData, dwSize, 0x28, usSpheres) || !ColRead(pData, dwSize, 0x2A, usBoxes) || !ColRead(pData, dwSize, 0x2C, usFaces) ||
            !ColRead(pData, dwSize, 0x2E, ucLines) || !ColRead(pData, dwSize, 0x30, dwFlags) || !ColRead(pData, dwSize, 0x34, dwSpheres) ||
            !ColRead(pData, dwSize, 0x38, dwBoxes) || !ColRead(pData, dwSize, 0x3C, dwLines) || !ColRead(pData, dwSize, 0x40, dwVertices) ||
            !ColRead(pData, dwSize, 0x44, dwFaces))
            return "header ends too early";
        if (!ColSpan(dwSize, dwSpheres, uint64_t(usSpheres) * 20, dwStart))
            return "spheres outside the file";
        if (!ColSpan(dwSize, dwBoxes, uint64_t(usBoxes) * 28, dwStart))
            return "boxes outside the file";
        if (!ColSpan(dwSize, dwLines, uint64_t(ucLines) * 24, dwStart))
            return "lines outside the file";
        if (const char* szFaces = ColFacesDamage(pData, dwSize, dwFaces, usFaces, dwVertices))
            return szFaces;
        if ((dwFlags & COL_FLAG_FACE_GROUPS) && usFaces)
        {
            DWORD dwFaceStart = dwFaces - COL_STRUCT_START, dwGroups = 0;
            if (dwFaceStart < 4 || !ColRead(pData, dwSize, dwFaceStart - 4, dwGroups) || uint64_t(dwGroups) * sizeof(SFaceGroup) > dwFaceStart - 4)
                return "face groups outside the file";
        }
        if (cVersion == '3')
        {
            DWORD dwShadowFaces = 0, dwShadowVertices = 0, dwShadowFaceOffset = 0;
            if (!ColRead(pData, dwSize, 0x4C, dwShadowFaces) || !ColRead(pData, dwSize, 0x50, dwShadowVertices) ||
                !ColRead(pData, dwSize, 0x54, dwShadowFaceOffset))
                return "header ends too early";
            if (dwShadowFaces > 65535)
                return "too many shadow faces";
            if (const char* szShadow = ColFacesDamage(pData, dwSize, dwShadowFaceOffset, dwShadowFaces, dwShadowVertices))
                return szShadow;
        }
        return nullptr;
    }
}

CColModel* CRenderWareSA::ReadCOL(const SString& buffer)
{
    if (buffer.size() < sizeof(ColModelFileHeader) + 16)
        return NULL;

    const ColModelFileHeader& header = *(ColModelFileHeader*)buffer.data();

    // Load the col model
    if (header.version[0] == 'C' && header.version[1] == 'O' && header.version[2] == 'L')
    {
        constexpr DWORD COL_FILE_INFO_SIZE = sizeof(header.version) + sizeof(header.size);
        constexpr DWORD COL_MODEL_NAME_SIZE = sizeof(header.name);
        constexpr DWORD GTA_COL2_HEADER_SIZE = 0x4C;
        constexpr DWORD GTA_COL3_HEADER_SIZE = 0x58;

        // GTA trusts the declared size when reading its version header and copying data. COL archives can contain trailing entries, so require the first entry
        // to fit rather than requiring it to consume the entire buffer.
        const uint64_t totalSize = static_cast<uint64_t>(header.size) + COL_FILE_INFO_SIZE;
        if (header.size < COL_MODEL_NAME_SIZE || totalSize > buffer.size())
            return NULL;

        const DWORD dataSize = header.size - COL_MODEL_NAME_SIZE;
        if ((header.version[3] == '2' && dataSize < GTA_COL2_HEADER_SIZE) || (header.version[3] == '3' && dataSize < GTA_COL3_HEADER_SIZE))
            return NULL;

        unsigned char* pModelData = (unsigned char*)buffer.data() + sizeof(ColModelFileHeader);

        if (header.version[3] == 'L' || header.version[3] == '2' || header.version[3] == '3')
        {
            if (const char* szDamage = ColDamage(pModelData, dataSize, header.version[3]))
            {
                m_strLastLoadError = SString("the COL is damaged: %s", szDamage);
                return NULL;
            }
        }

        // Create a new CColModel
        CColModelSA* pColModel = new CColModelSA();

        std::vector<unsigned char> grouped;
        DWORD                      dwLoadSize = dataSize;
        if ((header.version[3] == '2' && CColFaceGrouper::Build(pModelData, dataSize, GTA_COL2_HEADER_SIZE, grouped)) ||
            (header.version[3] == '3' && CColFaceGrouper::Build(pModelData, dataSize, GTA_COL3_HEADER_SIZE, grouped)))
        {
            pModelData = grouped.data();
            dwLoadSize = static_cast<DWORD>(grouped.size());
        }

        if (header.version[3] == 'L')
        {
            LoadCollisionModel(pModelData, pColModel->GetInterface(), NULL);
        }
        else if (header.version[3] == '2')
        {
            LoadCollisionModelVer2(pModelData, dwLoadSize, pColModel->GetInterface(), NULL);
        }
        else if (header.version[3] == '3')
        {
            LoadCollisionModelVer3(pModelData, dwLoadSize, pColModel->GetInterface(), NULL);
        }

        // Return the collision model
        return pColModel;
    }

    return NULL;
}

// Loads all atomics from a clump into a container struct and returns the number of atomics it loaded
unsigned int CRenderWareSA::LoadAtomics(RpClump* pClump, RpAtomicContainer* pAtomics)
{
    // iterate through all atomics in the clump
    SLoadAtomics data = {0};
    data.pReplacements = pAtomics;
    RpClumpForAllAtomics(pClump, LoadAtomicsCB, &data);

    // return the number of atomics that were added to the container
    return data.uiReplacements;
}

// Replaces all atomics for a specific model
typedef struct
{
    unsigned short usTxdID;
    RpClump*       pClump;
} SAtomicsReplacer;
bool AtomicsReplacer(RpAtomic* pAtomic, void* data)
{
    SAtomicsReplacer* pData = reinterpret_cast<SAtomicsReplacer*>(data);
    SRelatedModelInfo relatedModelInfo = {0};
    relatedModelInfo.pClump = pData->pClump;
    relatedModelInfo.bDeleteOldRwObject = true;
    CFileLoader_SetRelatedModelInfoCB(pAtomic, &relatedModelInfo);

    // The above function adds a reference to the model's TXD by either
    // calling CAtomicModelInfo::SetAtomic or CDamagableModelInfo::SetDamagedAtomic. Remove it again.
    CTxdStore_RemoveRef(pData->usTxdID);
    return true;
}

bool CRenderWareSA::ReplaceAllAtomicsInModel(RpClump* pNew, unsigned short usModelID)
{
    CModelInfo* pModelInfo = pGame->GetModelInfo(usModelID);

    if (pModelInfo)
    {
        RpAtomic* pOldAtomic = (RpAtomic*)pModelInfo->GetRwObject();

        if (reinterpret_cast<RpClump*>(pOldAtomic) != pNew && !DoContainTheSameGeometry(pNew, NULL, pOldAtomic))
        {
            // Clone the clump that's to be replaced (FUNC_AtomicsReplacer removes the atomics from the source clump)
            RpClump* pCopy = RpClumpClone(pNew);

            // Replace the atomics
            SAtomicsReplacer data;
            data.usTxdID = ((CBaseModelInfoSAInterface**)ARRAY_ModelInfo)[usModelID]->usTextureDictionary;
            data.pClump = pCopy;

            MemPutFast<DWORD>((DWORD*)DWORD_AtomicsReplacerModelID, usModelID);
            RpClumpForAllAtomics(pCopy, AtomicsReplacer, &data);

            // Get rid of the now empty copied clump
            RpClumpDestroy(pCopy);
        }
    }

    return true;
}

// Replaces all atomics in a vehicle
void CRenderWareSA::ReplaceAllAtomicsInClump(RpClump* pDst, RpAtomicContainer* pAtomics, unsigned int uiAtomics)
{
    SReplaceAll data;
    data.pClump = pDst;
    data.pReplacements = pAtomics;
    data.uiReplacements = uiAtomics;
    RpClumpForAllAtomics(pDst, ReplaceAllCB, &data);
}

// Replaces the wheels in a vehicle
void CRenderWareSA::ReplaceWheels(RpClump* pClump, RpAtomicContainer* pAtomics, unsigned int uiAtomics, const char* szWheel)
{
    // get the clump's frame
    RwFrame* pFrame = RpGetFrame(pClump);

    SReplaceWheels data;
    data.pClump = pClump;
    data.pReplacements = pAtomics;
    data.uiReplacements = uiAtomics;
    data.szName = szWheel;
    RpClumpForAllAtomics(pClump, ReplaceWheelsCB, &data);
}

// Repositions an atomic
void CRenderWareSA::RepositionAtomic(RpClump* pDst, RpClump* pSrc, const char* szName)
{
    RwFrame* pDstFrame = RpGetFrame(pDst);
    RwFrame* pSrcFrame = RpGetFrame(pSrc);
    RwFrameCopyMatrix(RwFrameFindFrame(pDstFrame, szName), RwFrameFindFrame(pSrcFrame, szName));
}

// Adds the atomics from a source clump (pSrc) to a destination clump (pDst)
void CRenderWareSA::AddAllAtomics(RpClump* pDst, RpClump* pSrc)
{
    RpClumpForAllAtomics(pSrc, AddAllAtomicsCB, pDst);
}

// Replaces dynamic parts of the vehicle (models that have two different versions: 'ok' and 'dam'), such as doors
// szName should be without the part suffix (e.g. 'door_lf' or 'door_rf', and not 'door_lf_dummy')
bool CRenderWareSA::ReplacePartModels(RpClump* pClump, RpAtomicContainer* pAtomics, unsigned int uiAtomics, const char* szName)
{
    // get the part's dummy name
    char szDummyName[16] = {0};
    snprintf(&szDummyName[0], 16, "%s_dummy", szName);

    // get the clump's frame
    RwFrame* pFrame = RpGetFrame(pClump);

    // get the part's dummy frame
    RwFrame* pPart = RwFrameFindFrame(pFrame, &szDummyName[0]);
    if (pPart == NULL)
        return false;

    // now replace all the objects in the frame
    SReplaceParts data = {0};
    data.pReplacements = pAtomics;
    data.uiReplacements = uiAtomics;
    data.szName = szName;
    RwFrameForAllObjects(pPart, ReplacePartsCB, &data);

    return true;
}

// Replaces a CColModel for a specific object identified by the object id (usModelID)
void CRenderWareSA::ReplaceCollisions(CColModel* pCol, unsigned short usModelID)
{
    DWORD*        pPool = (DWORD*)ARRAY_ModelInfo;
    CColModelSA*  pColModel = (CColModelSA*)pCol;
    CModelInfoSA* pModelInfoSA = (CModelInfoSA*)(pGame->GetModelInfo(usModelID));

    // Apply some low-level hacks (copies the old col area and sets a flag)
    DWORD pColModelInterface = (DWORD)pColModel->GetInterface();
    DWORD pOldColModelInterface = *((DWORD*)pPool[usModelID] + 20);
    MemOrFast<BYTE>(pPool[usModelID] + 0x13, 8);
    MemPutFast<BYTE>(pColModelInterface + 40, *((BYTE*)(pOldColModelInterface + 40)));

    // TODO: It seems that on entering the game, when this function is executed, the modelinfo array for this
    // model is still zero, leading to a crash!
    pModelInfoSA->IsLoaded();
}

// Destroys a DFF instance
void CRenderWareSA::DestroyDFF(RpClump* pClump)
{
    if (pClump)
        m_ClumpDestroyQueue.push_back(pClump);
}

void CRenderWareSA::DrainDestroyQueue(TIMEUS uiBudgetUs)
{
    const TIMEUS uiBegin = GetTimeUs();
    while (!m_TextureDestroyQueue.empty() || !m_ClumpDestroyQueue.empty())
    {
        if (!m_ClumpDestroyQueue.empty())
        {
            RpClump* pClump = m_ClumpDestroyQueue.front();
            m_ClumpDestroyQueue.pop_front();
            RpClumpDestroy(pClump);
        }
        if (!m_TextureDestroyQueue.empty())
        {
            RwTexture* pTex = m_TextureDestroyQueue.front();
            m_TextureDestroyQueue.pop_front();
            RwTextureDestroy(pTex);
        }
        if (static_cast<TIMEUS>(GetTimeUs() - uiBegin) >= uiBudgetUs)
            return;
    }
}

void CRenderWareSA::PulseDestroyQueue()
{
    const size_t uiLeft = m_TextureDestroyQueue.size() + m_ClumpDestroyQueue.size();
    if (uiLeft)
        DrainDestroyQueue(1000 + std::min<TIMEUS>(uiLeft / 4, 2000));
    CmlMemoryGuard();
}

void CRenderWareSA::CmlMemoryGuard()
{
    constexpr unsigned long long MB = 1024 * 1024;
    const DWORD                  dwNow = static_cast<DWORD>(GetTickCount32());
    if (dwNow - m_dwCmlGuardAt < 2000)
        return;
    m_dwCmlGuardAt = dwNow;
    MEMORYSTATUSEX status = {sizeof(status)};
    if (!GlobalMemoryStatusEx(&status))
        return;
    const unsigned long long ullFree = status.ullAvailVirtual;
    if (m_uiCmlCapBytes)
    {
        if (ullFree >= 640 * MB)
        {
            m_uiCmlCapBytes = 0;
            g_pCore->SetCmlStreamingCap(0);
        }
        else if (ullFree < 192 * MB && dwNow - m_dwCmlCapAt >= 30000 && m_uiCmlCapBytes > 160 * MB)
        {
            m_uiCmlCapBytes = std::max<size_t>(160 * MB, m_uiCmlCapBytes - 48 * MB);
            m_dwCmlCapAt = dwNow;
            g_pCore->SetCmlStreamingCap(m_uiCmlCapBytes);
        }
        return;
    }
    if (ullFree >= 288 * MB)
        return;
    DrainDestroyQueue(200000);
    const size_t uiLimit = *reinterpret_cast<DWORD*>(0x8A5A80);
    const size_t uiBase = std::min<size_t>(uiLimit, pGame->GetStreaming()->GetMemoryUsed());
    const size_t uiCap = std::max<size_t>(192 * MB, uiBase - std::min<size_t>(uiBase / 5, 64 * MB));
    if (uiCap >= uiLimit)
        return;
    m_uiCmlCapBytes = uiCap;
    m_dwCmlCapAt = dwNow;
    g_pCore->SetCmlStreamingCap(uiCap);
    if (dwNow - m_dwCmlGuardSaidAt > 600000 || !m_dwCmlGuardSaidAt)
    {
        m_dwCmlGuardSaidAt = dwNow;
        g_pCore->ChatEchoColor(SString("Grze kończy się pamięć, więc ograniczyłem pamięć na modele do %u MB. Jeśli gra zacznie się ciąć, wyjdź i wejdź ponownie na serwer.", static_cast<uint>(uiCap / MB)).c_str(), 255, 168, 0);
    }
}

namespace
{
    bool CanCommit(const MEMORYSTATUSEX& status)
    {
        constexpr DWORD MB = 1024 * 1024;
        if (status.ullAvailPageFile >= 512 * MB)
            return true;
        HANDLE hProbe = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE | SEC_COMMIT, 0, 256 * MB, nullptr);
        if (!hProbe)
            return false;
        CloseHandle(hProbe);
        return true;
    }
}

bool CRenderWareSA::MakeRoomForLoad()
{
    constexpr unsigned long long MB = 1024 * 1024;
    m_strLastLoadError.clear();
    constexpr uint MIN_FREE_VIDEO_MB = 512;
    MEMORYSTATUSEX               status = {sizeof(status)};
    if (!GlobalMemoryStatusEx(&status))
        return true;

    if (!m_TextureDestroyQueue.empty() || !m_ClumpDestroyQueue.empty())
    {
        DrainDestroyQueue(status.ullAvailVirtual < 512 * MB || !CanCommit(status) ? 60000000 : 2000);
        GlobalMemoryStatusEx(&status);
    }

    if (!CanCommit(status))
    {
        m_strLastLoadError = SString("system memory is full: %u MB left", static_cast<uint>(status.ullAvailPageFile / MB));
        return false;
    }
    if (status.ullAvailVirtual < 192 * MB)
    {
        m_strLastLoadError = SString("game memory is full: %u MB left", static_cast<uint>(status.ullAvailVirtual / MB));
        return false;
    }
    uint uiVideoFree;
    if (VideoMemory::GetFreeMegabytes(uiVideoFree) && uiVideoFree < MIN_FREE_VIDEO_MB)
    {
        m_strLastLoadError = SString("video memory is full: %u MB left", uiVideoFree);
        return false;
    }

    if (status.ullAvailVirtual >= 512 * MB)
        return true;

    MEMORY_BASIC_INFORMATION info{};
    for (uintptr_t uiAddress = 0x10000; VirtualQuery(reinterpret_cast<void*>(uiAddress), &info, sizeof(info));)
    {
        if (info.State == MEM_FREE && info.RegionSize >= 16 * MB)
            return true;
        const uintptr_t uiNext = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (uiNext <= uiAddress)
            break;
        uiAddress = uiNext;
    }
    m_strLastLoadError = "game memory is full: no free 16 MB block";
    return false;
}

// Destroys a TXD instance
void CRenderWareSA::DestroyTXD(RwTexDictionary* pTXD)
{
    if (pTXD)
        RwTexDictionaryDestroy(pTXD);
}

// Destroys a texture instance
void CRenderWareSA::DestroyTexture(RwTexture* pTex)
{
    if (pTex)
    {
        ScriptRemovedTexture(pTex);
        if (pTex->txd)
            RwTexDictionaryRemoveTexture(pTex->txd, pTex);
        m_TextureDestroyQueue.push_back(pTex);
    }
}

void CRenderWareSA::RwTexDictionaryRemoveTexture(RwTexDictionary* pTXD, RwTexture* pTex)
{
    if (pTex->txd != pTXD)
        return;

    pTex->TXDList.next->prev = pTex->TXDList.prev;
    pTex->TXDList.prev->next = pTex->TXDList.next;
    pTex->txd = NULL;
}

short CRenderWareSA::CTxdStore_GetTxdRefcount(unsigned short usTxdID)
{
    return *(short*)(*(*(DWORD**)0xC8800C) + 0xC * usTxdID + 4);
}

bool CRenderWareSA::RwTexDictionaryContainsTexture(RwTexDictionary* pTXD, RwTexture* pTex)
{
    return pTex->txd == pTXD;
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::TxdForceUnload
//
// 1. Unload txd from memory
// 2. Cross fingers
//
// Why do we do this?
// Player model adds (seemingly) unnecessary refs
// (Will crash if anything is actually using the txd)
//
// No idea what will happen if there is a custom txd replacement
//
////////////////////////////////////////////////////////////////
void CRenderWareSA::TxdForceUnload(ushort usTxdId, bool bDestroyTextures)
{
    RwTexDictionary* pTxd = CTxdStore_GetTxd(usTxdId);
    if (!pTxd)
        return;

    // We can abandon the textures instead of destroy. It might be safer, but will cause a memory leak
    if (bDestroyTextures)
    {
        // Unref the textures
        std::vector<RwTexture*> textureList;
        pGame->GetRenderWareSA()->GetTxdTextures(textureList, pTxd);
        for (std::vector<RwTexture*>::iterator iter = textureList.begin(); iter != textureList.end(); iter++)
        {
            RwTexture* pTexture = *iter;
            while (pTexture->refs > 1)
                RwTextureDestroy(pTexture);
            RwTextureDestroy(pTexture);
        }
    }

    // Need to have at least one ref for RemoveRef to work correctly
    if (CTxdStore_GetNumRefs(usTxdId) == 0)
    {
        CTxdStore_AddRef(usTxdId);
    }

    while (CTxdStore_GetNumRefs(usTxdId) > 0)
    {
        CTxdStore_RemoveRef(usTxdId);
    }
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetTXDIDForModelID
//
// Get a TXD ID associated with the model ID
//
////////////////////////////////////////////////////////////////
ushort CRenderWareSA::GetTXDIDForModelID(ushort usModelID)
{
    if (usModelID >= pGame->GetBaseIDforTXD() && usModelID < pGame->GetBaseIDforCOL())
    {
        // Get global TXD ID instead
        if (!pGame->GetModelInfo(usModelID))
            return 0;

        return usModelID - pGame->GetBaseIDforTXD();
    }
    else
    {
        // Get the CModelInfo's TXD ID

        // Ensure valid
        if (usModelID >= pGame->GetBaseIDforTXD() || !((CBaseModelInfoSAInterface**)ARRAY_ModelInfo)[usModelID])
            return 0;

        return ((CBaseModelInfoSAInterface**)ARRAY_ModelInfo)[usModelID]->usTextureDictionary;
    }
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetModelTextureNames
//
// Get list of texture names associated with the model
// Will try to load the model if needed
//
////////////////////////////////////////////////////////////////
void CRenderWareSA::GetModelTextureNames(std::vector<SString>& outNameList, ushort usModelId)
{
    outNameList.clear();

    // Special case for CJ
    if (usModelId == 0)
    {
        outNameList.push_back("CJ");
        return;
    }

    ushort usTxdId = GetTXDIDForModelID(usModelId);

    if (usTxdId == 0)
        return;

    // Get the TXD corresponding to this ID
    RwTexDictionary* pTXD = CTxdStore_GetTxd(usTxdId);

    bool bLoadedModel = false;
    if (!pTXD)
    {
        // Try model load
        bLoadedModel = true;
        pGame->GetModelInfo(usModelId)->Request(BLOCKING, "CRenderWareSA::GetModelTextureNames");
        pTXD = CTxdStore_GetTxd(usTxdId);
    }

    std::vector<RwTexture*> textureList;
    GetTxdTextures(textureList, pTXD);

    for (std::vector<RwTexture*>::iterator iter = textureList.begin(); iter != textureList.end(); iter++)
    {
        outNameList.push_back((*iter)->name);
    }

    if (bLoadedModel)
        ((void(__cdecl*)(unsigned short))FUNC_RemoveModel)(usModelId);
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetModelTextures
//
// Get textures associated with the model
// Will try to load the model if needed
//
////////////////////////////////////////////////////////////////
bool CRenderWareSA::GetModelTextures(std::vector<std::tuple<std::string, CPixels>>& outTextureList, ushort usModelId, std::vector<SString> vTextureNames)
{
    outTextureList.clear();

    ushort usTxdId = GetTXDIDForModelID(usModelId);

    if (usTxdId == 0)
        return false;

    // Get the TXD corresponding to this ID
    RwTexDictionary* pTXD = CTxdStore_GetTxd(usTxdId);

    bool bLoadedModel = false;
    if (!pTXD)
    {
        // Try model load
        bLoadedModel = true;
        pGame->GetModelInfo(usModelId)->Request(BLOCKING, "CRenderWareSA::GetModelTextures");
        pTXD = CTxdStore_GetTxd(usTxdId);
    }

    std::vector<RwTexture*> rwTextureList;
    GetTxdTextures(rwTextureList, pTXD);

    // If any texture names specified in vTextureNames, we should only return these
    bool bExcludeTextures = false;

    if (vTextureNames.size() > 0)
        bExcludeTextures = true;

    for (RwTexture* pTexture : rwTextureList)
    {
        SString strTextureName = pTexture->name;
        bool    bValidTexture = false;

        if (bExcludeTextures)
        {
            for (const auto& str : vTextureNames)
            {
                if (WildcardMatchI(strTextureName, str))
                {
                    bValidTexture = true;
                }
            }
        }
        else
            bValidTexture = true;

        if (bValidTexture)
        {
            RwD3D9Raster* pD3DRaster = (RwD3D9Raster*)(&pTexture->raster->renderResource);
            CPixels       texture;
            g_pCore->GetGraphics()->GetPixelsManager()->GetTexturePixels(pD3DRaster->texture, texture);
            outTextureList.emplace_back(strTextureName, std::move(texture));
        }
    }

    if (bLoadedModel)
        ((void(__cdecl*)(unsigned short))FUNC_RemoveModel)(usModelId);

    return true;
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetTxdTextures
//
// If TXD must already be loaded
//
////////////////////////////////////////////////////////////////
void CRenderWareSA::GetTxdTextures(std::vector<RwTexture*>& outTextureList, ushort usTxdId)
{
    if (usTxdId == 0)
        return;

    // Get the TXD corresponding to this ID
    RwTexDictionary* pTXD = CTxdStore_GetTxd(usTxdId);

    if (!pTXD)
        return;

    GetTxdTextures(outTextureList, pTXD);
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetTxdTextures
//
// Get textures from a TXD
//
////////////////////////////////////////////////////////////////
void CRenderWareSA::GetTxdTextures(std::vector<RwTexture*>& outTextureList, RwTexDictionary* pTXD)
{
    if (pTXD)
    {
        RwTexDictionaryForAllTextures(pTXD, StaticGetTextureCB, &outTextureList);
    }
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::StaticGetTextureCB
//
// Callback used in GetTxdTextures
//
////////////////////////////////////////////////////////////////
bool CRenderWareSA::StaticGetTextureCB(RwTexture* texture, std::vector<RwTexture*>* pTextureList)
{
    if (!texture || pTextureList->size() >= 4096)
        return false;
    pTextureList->push_back(texture);
    return true;
}

////////////////////////////////////////////////////////////////
//
// CRenderWareSA::GetTextureName
//
// Only called by CRenderItemManager::GetVisibleTextureNames ?
//
////////////////////////////////////////////////////////////////
const char* CRenderWareSA::GetTextureName(CD3DDUMMY* pD3DData)
{
    STexInfo** ppTexInfo = MapFind(m_D3DDataTexInfoMap, pD3DData);
    if (ppTexInfo)
        return (*ppTexInfo)->strTextureName;
    if (!pD3DData)
        return FAKE_NAME_NO_TEXTURE;
    return "";
}

// Note: GetEmptyMapKey/GetDeletedMapKey for CD3DDUMMY* are now declared in CRenderWareSA.ShaderSupport.h
// to ensure they are visible before CFastHashMap<CD3DDUMMY*, ...> template instantiatin

RwFrame* CRenderWareSA::GetFrameFromName(RpClump* pRoot, SString strName)
{
    return RwFrameFindFrame(RpGetFrame(pRoot), strName);
}

void CRenderWareSA::CMatrixToRwMatrix(const CMatrix& mat, RwMatrix& rwOutMatrix)
{
    rwOutMatrix.right = (RwV3d&)mat.vRight;
    rwOutMatrix.up = (RwV3d&)mat.vFront;
    rwOutMatrix.at = (RwV3d&)mat.vUp;
    rwOutMatrix.pos = (RwV3d&)mat.vPos;
}

void CRenderWareSA::RwMatrixToCMatrix(const RwMatrix& rwMatrix, CMatrix& matOut)
{
    matOut.vRight = (CVector&)rwMatrix.right;
    matOut.vFront = (CVector&)rwMatrix.up;
    matOut.vUp = (CVector&)rwMatrix.at;
    matOut.vPos = (CVector&)rwMatrix.pos;
}

void CRenderWareSA::RwMatrixGetRotation(const RwMatrix& rwMatrix, CVector& vecOutRotation)
{
    CMatrix matTemp;
    RwMatrixToCMatrix(rwMatrix, matTemp);
    vecOutRotation = matTemp.GetRotation();
}

void CRenderWareSA::RwMatrixSetRotation(RwMatrix& rwInOutMatrix, const CVector& vecRotation)
{
    CMatrix matTemp;
    RwMatrixToCMatrix(rwInOutMatrix, matTemp);
    matTemp.SetRotation(vecRotation);
    rwInOutMatrix.right = (RwV3d&)matTemp.vRight;
    rwInOutMatrix.up = (RwV3d&)matTemp.vFront;
    rwInOutMatrix.at = (RwV3d&)matTemp.vUp;
}

void CRenderWareSA::RwMatrixGetPosition(const RwMatrix& rwMatrix, CVector& vecOutPosition)
{
    vecOutPosition = (CVector&)rwMatrix.pos;
}

void CRenderWareSA::RwMatrixSetPosition(RwMatrix& rwInOutMatrix, const CVector& vecPosition)
{
    rwInOutMatrix.pos = (RwV3d&)vecPosition;
}

void CRenderWareSA::RwMatrixGetScale(const RwMatrix& rwMatrix, CVector& vecOutScale)
{
    CMatrix matTemp;
    RwMatrixToCMatrix(rwMatrix, matTemp);
    vecOutScale = matTemp.GetScale();
}

void CRenderWareSA::RwMatrixSetScale(RwMatrix& rwInOutMatrix, const CVector& vecScale)
{
    CMatrix matTemp;
    RwMatrixToCMatrix(rwInOutMatrix, matTemp);
    matTemp.SetScale(vecScale);
    rwInOutMatrix.right = (RwV3d&)matTemp.vRight;
    rwInOutMatrix.up = (RwV3d&)matTemp.vFront;
    rwInOutMatrix.at = (RwV3d&)matTemp.vUp;
}
