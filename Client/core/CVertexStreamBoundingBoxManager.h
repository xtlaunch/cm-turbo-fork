/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:
 *  PURPOSE:
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "CBox.h"
#include <unordered_map>

//
//  Used to track blocks of vertices in a vertex buffer
//
class CRangeBoundsMap
{
    struct SItem
    {
        uint uiStart;
        uint uiLength;
        CBox box;
    };

    std::unordered_map<uint64, SItem> itemMap;

    uint64 MakeKey(uint64 uiStart, uint64 uiLength) const { return uiStart << 32 | uiLength; }

public:
    void SetRange(const uint uiStart, const uint uiLength, const CBox& boundingBox)
    {
        const uint64 key = MakeKey(uiStart, uiLength);
        SItem        item = {uiStart, uiLength, boundingBox};
        itemMap[key] = item;
    }

    bool IsRangeSet(const uint uiStart, const uint uiLength, CBox& outBoundingBox) const
    {
        const uint64 key = MakeKey(uiStart, uiLength);
        const auto iter = itemMap.find(key);
        if (iter == itemMap.end())
            return false;
        outBoundingBox = iter->second.box;
        return true;
    }

    void UnsetRange(const uint uiStart, const uint uiLength)
    {
        for (auto iter = itemMap.begin(); iter != itemMap.end();)
        {
            const SItem& item = iter->second;

            // Detect overlap of the ranges
            if ((uiStart + uiLength >= item.uiStart) && (item.uiStart + item.uiLength > uiStart))
                iter = itemMap.erase(iter);
            else
                ++iter;
        }
    }
};

//
// SStreamBoundsInfo
//
struct SStreamBoundsInfo
{
    CRangeBoundsMap ConvertedRanges;
};

struct SCurrentStateInfo2
{
private:
    SCurrentStateInfo2(const SCurrentStateInfo2& other);
    SCurrentStateInfo2& operator=(const SCurrentStateInfo2& other);

    void ReleaseComReferences()
    {
        SAFE_RELEASE(stream.pStreamData);
        SAFE_RELEASE(pIndexData);
        SAFE_RELEASE(decl.pVertexDeclaration);
    }

public:
    SCurrentStateInfo2() { ZERO_POD_STRUCT(this); }

    ~SCurrentStateInfo2() { ReleaseComReferences(); }

    // Info to DrawIndexPrimitive
    struct
    {
        D3DPRIMITIVETYPE PrimitiveType;
        INT              BaseVertexIndex;
        UINT             MinVertexIndex;
        UINT             NumVertices;
        UINT             startIndex;
        UINT             primCount;
    } args;

    // Render state
    struct
    {
        IDirect3DVertexBuffer9* pStreamData;
        UINT                    OffsetInBytes;
        UINT                    Stride;
        WORD                    elementOffset;
    } stream;

    IDirect3DIndexBuffer9* pIndexData;

    struct
    {
        IDirect3DVertexDeclaration9* pVertexDeclaration;
        D3DVERTEXELEMENT9            elements[MAXD3DDECLLENGTH];
        UINT                         numElements;
        D3DVERTEXBUFFER_DESC         VertexBufferDesc;
    } decl;
};

//
// CVertexStreamBoundingBoxManager
//
class CVertexStreamBoundingBoxManager
{
public:
    ZERO_ON_NEW
    CVertexStreamBoundingBoxManager();
    virtual ~CVertexStreamBoundingBoxManager();

    void  OnDeviceCreate(IDirect3DDevice9* pDevice);
    float GetDistanceSqToGeometry(D3DPRIMITIVETYPE PrimitiveType, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount);
    void  OnVertexBufferDestroy(IDirect3DVertexBuffer9* pStreamData);
    void  OnVertexBufferRangeInvalidated(IDirect3DVertexBuffer9* pStreamData, uint Offset, uint Size);

    static CVertexStreamBoundingBoxManager* GetSingleton();
    static CVertexStreamBoundingBoxManager* GetExistingSingleton();
    static void                             DestroySingleton();

protected:
    float CalcDistanceSq(const CBox& boundingBox);
    bool  GetCachedBoundingBox(INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, CBox& outBoundingBox);
    bool  CheckCanDoThis(SCurrentStateInfo2& state);
    bool  GetVertexStreamBoundingBox(SCurrentStateInfo2& state, CBox& outBoundingBox);
    bool  ComputeVertexStreamBoundingBox(SCurrentStateInfo2& state, uint ReadOffsetStart, uint ReadSize, CBox& outBoundingBox);

    SStreamBoundsInfo* GetStreamBoundsInfo(IDirect3DVertexBuffer9* pStreamData);
    SStreamBoundsInfo* CreateStreamBoundsInfo(const SCurrentStateInfo2& state);

    IDirect3DDevice9*                       m_pDevice;
    std::unordered_map<void*, SStreamBoundsInfo> m_StreamBoundsInfoMap;
    D3DXMATRIX                              m_matLastView;
    CVector                                 m_vecLastCamPos;
    bool                                    m_bLastViewValid = false;
    static CVertexStreamBoundingBoxManager* ms_Singleton;
};
