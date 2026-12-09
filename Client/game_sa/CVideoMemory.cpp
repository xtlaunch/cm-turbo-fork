#include "StdInc.h"
#include "CVideoMemory.h"
#include <dxgi1_4.h>
#include <initializer_list>

namespace
{
    struct SUsage
    {
        UINT64 ullUsed = 0;
        UINT64 ullBudget = 0;
        UINT64 ullFree = 0;
    };

    bool Query(IDXGIAdapter3* pAdapter, SUsage& usage)
    {
        for (const DXGI_MEMORY_SEGMENT_GROUP group : {DXGI_MEMORY_SEGMENT_GROUP_LOCAL, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL})
        {
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            if (FAILED(pAdapter->QueryVideoMemoryInfo(0, group, &info)))
                return false;
            usage.ullUsed += info.CurrentUsage;
            usage.ullBudget += info.Budget;
            if (info.Budget > info.CurrentUsage)
                usage.ullFree += info.Budget - info.CurrentUsage;
        }
        return usage.ullBudget != 0;
    }

    IDXGIAdapter3* FindAdapter()
    {
        const HMODULE hModule = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!hModule)
            return nullptr;
        using CreateFactory_t = HRESULT(WINAPI*)(REFIID, void**);
        const auto     pfnCreate = reinterpret_cast<CreateFactory_t>(GetProcAddress(hModule, "CreateDXGIFactory1"));
        IDXGIFactory1* pFactory = nullptr;
        if (!pfnCreate || FAILED(pfnCreate(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pFactory))))
            return nullptr;

        IDXGIAdapter3* pBest = nullptr;
        UINT64         ullBest = 0;
        IDXGIAdapter1* pAdapter = nullptr;
        for (UINT i = 0; SUCCEEDED(pFactory->EnumAdapters1(i, &pAdapter)); ++i)
        {
            IDXGIAdapter3* pAdapter3 = nullptr;
            SUsage         usage;
            if (SUCCEEDED(pAdapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&pAdapter3))))
            {
                if (Query(pAdapter3, usage) && usage.ullUsed > ullBest)
                {
                    if (pBest)
                        pBest->Release();
                    pBest = pAdapter3;
                    ullBest = usage.ullUsed;
                }
                else
                    pAdapter3->Release();
            }
            pAdapter->Release();
        }
        pFactory->Release();
        return pBest;
    }
}

bool VideoMemory::GetFreeMegabytes(unsigned int& uiFree)
{
    static IDXGIAdapter3* const pAdapter = FindAdapter();
    SUsage                      usage;
    if (!pAdapter || !Query(pAdapter, usage))
        return false;
    uiFree = static_cast<unsigned int>(usage.ullFree >> 20);
    return true;
}
