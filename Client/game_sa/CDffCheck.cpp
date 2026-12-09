#include "StdInc.h"
#include "CDffCheck.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    constexpr uint32_t CHUNK_STRUCT = 0x01;
    constexpr uint32_t CHUNK_EXTENSION = 0x03;
    constexpr uint32_t CHUNK_MATERIAL = 0x07;
    constexpr uint32_t CHUNK_MATLIST = 0x08;
    constexpr uint32_t CHUNK_FRAMELIST = 0x0E;
    constexpr uint32_t CHUNK_GEOMETRY = 0x0F;
    constexpr uint32_t CHUNK_CLUMP = 0x10;
    constexpr uint32_t CHUNK_ATOMIC = 0x14;
    constexpr uint32_t CHUNK_GEOMETRYLIST = 0x1A;
    constexpr uint32_t CHUNK_BINMESH = 0x50E;

    constexpr uint32_t FLAG_TEXTURED = 0x04;
    constexpr uint32_t FLAG_PRELIT = 0x08;
    constexpr uint32_t FLAG_TEXTURED2 = 0x80;
    constexpr uint32_t FLAG_NATIVE = 0x01000000;

    struct SUnknown
    {
    };

    struct SDamage
    {
        const char* szReason;
    };

    class CReader
    {
    public:
        CReader(const uint8_t* pData, size_t uiSize) : m_pPos(pData), m_pEnd(pData + uiSize) {}

        size_t Left() const { return m_pEnd - m_pPos; }

        const uint8_t* Take(uint64_t ullSize)
        {
            if (ullSize > Left())
                throw SUnknown{};
            const uint8_t* pResult = m_pPos;
            m_pPos += static_cast<size_t>(ullSize);
            return pResult;
        }

        uint32_t U32()
        {
            uint32_t uiValue;
            memcpy(&uiValue, Take(4), 4);
            return uiValue;
        }

        CReader Chunk(uint32_t uiType, uint32_t* puiVersion = nullptr)
        {
            uint32_t uiFound = U32(), uiSize = U32(), uiVersion = U32();
            if (uiFound != uiType)
                throw SUnknown{};
            if (puiVersion)
                *puiVersion = uiVersion;
            return CReader(Take(uiSize), uiSize);
        }

        bool NextIs(uint32_t uiType) const
        {
            uint32_t uiFound;
            if (Left() < 12)
                return false;
            memcpy(&uiFound, m_pPos, 4);
            return uiFound == uiType;
        }

    private:
        const uint8_t* m_pPos;
        const uint8_t* m_pEnd;
    };

    uint32_t UnpackVersion(uint32_t uiLib)
    {
        if (uiLib & 0xFFFF0000)
            return ((uiLib >> 14 & 0x3FF00) + 0x30000) | (uiLib >> 16 & 0x3F);
        return uiLib << 8;
    }

    uint16_t ReadU16(const uint8_t* pData)
    {
        uint16_t usValue;
        memcpy(&usValue, pData, 2);
        return usValue;
    }

    uint32_t ReadU32(const uint8_t* pData)
    {
        uint32_t uiValue;
        memcpy(&uiValue, pData, 4);
        return uiValue;
    }

    uint32_t CheckMaterialList(CReader& list)
    {
        CReader        header = list.Chunk(CHUNK_STRUCT);
        const uint32_t uiCount = header.U32();
        if (uiCount > header.Left() / 4)
            throw SUnknown{};
        for (uint32_t i = 0; i < uiCount; ++i)
        {
            const uint32_t uiIndex = header.U32();
            if (uiIndex == 0xFFFFFFFF)
                list.Chunk(CHUNK_MATERIAL);
            else if (uiIndex >= i)
                throw SDamage{"material pointing at a missing material"};
        }
        return uiCount;
    }

    void CheckBinMesh(CReader mesh, uint32_t uiVertices, uint32_t uiMaterials)
    {
        mesh.U32();
        const uint32_t uiMeshes = mesh.U32();
        const uint32_t uiTotal = mesh.U32();
        uint64_t       ullSum = 0;
        if (uiMeshes > 0xFFFF)
            throw SDamage{"too many meshes"};
        for (uint32_t i = 0; i < uiMeshes; ++i)
        {
            const uint32_t uiIndices = mesh.U32();
            const uint32_t uiMaterial = mesh.U32();
            if (uiMaterial >= uiMaterials)
                throw SDamage{"mesh using a missing material"};
            ullSum += uiIndices;
            if (ullSum > uiTotal)
                throw SDamage{"more mesh indices than declared"};
            const uint8_t* pIndices = mesh.Take(static_cast<uint64_t>(uiIndices) * 4);
            for (uint32_t j = 0; j < uiIndices; ++j)
            {
                if (ReadU32(pIndices + j * 4) >= uiVertices)
                    throw SDamage{"mesh using a missing vertex"};
            }
        }
    }

    void CheckGeometry(CReader geometry, uint32_t uiVersion)
    {
        CReader        data = geometry.Chunk(CHUNK_STRUCT);
        const uint32_t uiFormat = data.U32();
        const uint32_t uiTriangles = data.U32();
        const uint32_t uiVertices = data.U32();
        const uint32_t uiMorphs = data.U32();
        if (uiFormat & FLAG_NATIVE)
            return;
        if (uiVersion < 0x34000)
            data.Take(12);
        if (uiFormat & FLAG_PRELIT)
            data.Take(static_cast<uint64_t>(uiVertices) * 4);
        uint32_t uiCoords = uiFormat >> 16 & 0xFF;
        if (!uiCoords)
            uiCoords = uiFormat & FLAG_TEXTURED2 ? 2 : uiFormat & FLAG_TEXTURED ? 1 : 0;
        data.Take(static_cast<uint64_t>(uiVertices) * 8 * uiCoords);
        const uint8_t* pTriangles = data.Take(static_cast<uint64_t>(uiTriangles) * 8);
        for (uint32_t i = 0; i < uiMorphs; ++i)
        {
            data.Take(16);
            const uint32_t uiHasVertices = data.U32();
            const uint32_t uiHasNormals = data.U32();
            data.Take(static_cast<uint64_t>(uiVertices) * 12 * ((uiHasVertices ? 1 : 0) + (uiHasNormals ? 1 : 0)));
        }

        CReader        list = geometry.Chunk(CHUNK_MATLIST);
        const uint32_t uiMaterials = CheckMaterialList(list);

        bool bBinMesh = false;
        if (geometry.NextIs(CHUNK_EXTENSION))
        {
            CReader extension = geometry.Chunk(CHUNK_EXTENSION);
            while (extension.Left() >= 12)
            {
                if (extension.NextIs(CHUNK_BINMESH))
                {
                    bBinMesh = true;
                    CheckBinMesh(extension.Chunk(CHUNK_BINMESH), uiVertices, uiMaterials);
                }
                else
                {
                    extension.U32();
                    const uint32_t uiSize = extension.U32();
                    extension.U32();
                    extension.Take(uiSize);
                }
            }
        }

        if (bBinMesh)
            return;
        for (uint32_t i = 0; i < uiTriangles; ++i)
        {
            const uint8_t* pTriangle = pTriangles + i * 8;
            if (ReadU16(pTriangle) >= uiVertices || ReadU16(pTriangle + 2) >= uiVertices || ReadU16(pTriangle + 6) >= uiVertices)
                throw SDamage{"triangle using a missing vertex"};
            if (ReadU16(pTriangle + 4) >= uiMaterials)
                throw SDamage{"triangle using a missing material"};
        }
    }

    void CheckClump(CReader clump)
    {
        CReader        header = clump.Chunk(CHUNK_STRUCT);
        const uint32_t uiAtomics = header.U32();

        CReader        frameList = clump.Chunk(CHUNK_FRAMELIST);
        CReader        frames = frameList.Chunk(CHUNK_STRUCT);
        const uint32_t uiFrames = frames.U32();
        for (uint32_t i = 0; i < uiFrames; ++i)
        {
            const int32_t iParent = static_cast<int32_t>(ReadU32(frames.Take(56) + 48));
            if (iParent >= static_cast<int32_t>(i))
                throw SDamage{"part attached to a missing part"};
        }

        CReader        geometryList = clump.Chunk(CHUNK_GEOMETRYLIST);
        const uint32_t uiGeometries = geometryList.Chunk(CHUNK_STRUCT).U32();
        for (uint32_t i = 0; i < uiGeometries; ++i)
        {
            uint32_t uiLib = 0;
            CReader  geometry = geometryList.Chunk(CHUNK_GEOMETRY, &uiLib);
            CheckGeometry(geometry, UnpackVersion(uiLib));
        }

        for (uint32_t i = 0; i < uiAtomics; ++i)
        {
            CReader atomic = clump.Chunk(CHUNK_ATOMIC).Chunk(CHUNK_STRUCT);
            if (atomic.U32() >= uiFrames)
                throw SDamage{"object attached to a missing part"};
            if (atomic.U32() >= uiGeometries)
                throw SDamage{"object using a missing geometry"};
        }
    }
}

const char* DffCheck::FindDamage(const void* pData, size_t uiSize)
{
    try
    {
        CReader reader(static_cast<const uint8_t*>(pData), uiSize);
        while (!reader.NextIs(CHUNK_CLUMP))
        {
            reader.U32();
            const uint32_t uiSkip = reader.U32();
            reader.U32();
            reader.Take(uiSkip);
        }
        reader.U32();
        const uint32_t uiClump = reader.U32();
        reader.U32();
        const size_t uiLength = std::min<size_t>(uiClump, reader.Left());
        CheckClump(CReader(reader.Take(uiLength), uiLength));
    }
    catch (const SDamage& damage)
    {
        return damage.szReason;
    }
    catch (const SUnknown&)
    {
    }
    return nullptr;
}
