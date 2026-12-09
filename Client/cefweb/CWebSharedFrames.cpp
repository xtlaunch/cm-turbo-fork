#include "StdInc.h"
#include "CWebSharedFrames.h"
#include <dxgi1_2.h>
#include <algorithm>
#include <atomic>
#include <cstdio>

namespace
{
    template <typename T>
    void Drop(T*& p)
    {
        if (p)
        {
            p->Release();
            p = nullptr;
        }
    }

    struct SDevice
    {
        LUID                 luid{};
        ID3D11Device*        pDevice = nullptr;
        ID3D11Device1*       pDevice1 = nullptr;
        ID3D11DeviceContext* pContext = nullptr;
    };

    using PFN_CreateFactory = HRESULT(WINAPI*)(REFIID, void**);

    std::mutex           g_Mutex;
    SDevice              g_Device;
    SDevice              g_ReadDevice;
    std::atomic<bool>    g_bEnabled{false};
    bool                 g_bProbed = false;

    HMODULE SystemLibrary(const wchar_t* szName)
    {
        return LoadLibraryExW(szName, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }

    void Close(SDevice& device)
    {
        Drop(device.pContext);
        Drop(device.pDevice1);
        Drop(device.pDevice);
    }

    bool Open(IDXGIAdapter1* pAdapter, SDevice& device)
    {
        static const auto pfnCreate = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(GetProcAddress(SystemLibrary(L"d3d11.dll"), "D3D11CreateDevice"));
        if (!pfnCreate)
            return false;

        D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        if (FAILED(pfnCreate(pAdapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 2, D3D11_SDK_VERSION, &device.pDevice,
                             nullptr, &device.pContext)) ||
            FAILED(device.pDevice->QueryInterface(__uuidof(ID3D11Device1), reinterpret_cast<void**>(&device.pDevice1))))
        {
            Close(device);
            return false;
        }

        DXGI_ADAPTER_DESC1 desc{};
        pAdapter->GetDesc1(&desc);
        device.luid = desc.AdapterLuid;
        return true;
    }

    template <typename Fn>
    void EachAdapter(Fn&& fn)
    {
        static const auto pfnFactory = reinterpret_cast<PFN_CreateFactory>(GetProcAddress(SystemLibrary(L"dxgi.dll"), "CreateDXGIFactory1"));
        IDXGIFactory1*    pFactory = nullptr;
        if (!pfnFactory || FAILED(pfnFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pFactory))))
            return;

        IDXGIAdapter1* pAdapter = nullptr;
        for (UINT i = 0; pFactory->EnumAdapters1(i, &pAdapter) == S_OK; i++)
        {
            DXGI_ADAPTER_DESC1 desc{};
            pAdapter->GetDesc1(&desc);
            const bool bStop = !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && fn(pAdapter, desc);
            Drop(pAdapter);
            if (bStop)
                break;
        }
        pFactory->Release();
    }

    ID3D11Texture2D* OpenTexture(SDevice& device, HANDLE hTexture)
    {
        ID3D11Texture2D* pTexture = nullptr;
        if (!device.pDevice1 || FAILED(device.pDevice1->OpenSharedResource1(hTexture, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&pTexture))))
            return nullptr;
        return pTexture;
    }

    bool IsBgra(DXGI_FORMAT format)
    {
        return format == DXGI_FORMAT_B8G8R8A8_UNORM || format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || format == DXGI_FORMAT_B8G8R8A8_TYPELESS;
    }

    bool IsRgba(DXGI_FORMAT format)
    {
        return format == DXGI_FORMAT_R8G8B8A8_UNORM || format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || format == DXGI_FORMAT_R8G8B8A8_TYPELESS;
    }

    D3D11_BOX VisibleBox(const RECT& visible, const D3D11_TEXTURE2D_DESC& desc)
    {
        D3D11_BOX box{0, 0, 0, desc.Width, desc.Height, 1};
        if (visible.left >= 0 && visible.top >= 0 && visible.right > visible.left && visible.bottom > visible.top &&
            visible.right <= static_cast<LONG>(desc.Width) && visible.bottom <= static_cast<LONG>(desc.Height))
            box = D3D11_BOX{static_cast<UINT>(visible.left), static_cast<UINT>(visible.top), 0, static_cast<UINT>(visible.right),
                            static_cast<UINT>(visible.bottom), 1};
        return box;
    }

    bool CreateShared(UINT uiWidth, UINT uiHeight, ID3D11Texture2D*& pTexture, HANDLE& hShared)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = uiWidth;
        desc.Height = uiHeight;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED;

        IDXGIResource* pResource = nullptr;
        if (FAILED(g_Device.pDevice->CreateTexture2D(&desc, nullptr, &pTexture)))
            return false;
        if (FAILED(pTexture->QueryInterface(__uuidof(IDXGIResource), reinterpret_cast<void**>(&pResource))) || FAILED(pResource->GetSharedHandle(&hShared)))
        {
            Drop(pResource);
            Drop(pTexture);
            return false;
        }
        Drop(pResource);
        return hShared != nullptr;
    }

    HRESULT CreateTextureGuarded(IDirect3DDevice9* pDevice, UINT uiWidth, UINT uiHeight, IDirect3DTexture9** ppTexture, HANDLE* phShared)
    {
        __try
        {
            return pDevice->CreateTexture(uiWidth, uiHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, ppTexture, phShared);
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            *ppTexture = nullptr;
            return E_FAIL;
        }
    }

    bool OpenIn9(IDirect3DDevice9* pDevice, UINT uiWidth, UINT uiHeight, HANDLE hShared, IDirect3DTexture9*& pTexture)
    {
        HANDLE hOpen = hShared;
        return SUCCEEDED(CreateTextureGuarded(pDevice, uiWidth, uiHeight, &pTexture, &hOpen)) && pTexture;
    }
}

bool CWebSharedFrames::IsEnabled()
{
    return g_bEnabled;
}

void CWebSharedFrames::Disable()
{
    g_bEnabled = false;
}

bool CWebSharedFrames::Probe(IDirect3DDevice9* pDevice, std::string& strInfo)
{
    std::scoped_lock lock(g_Mutex);
    if (g_bProbed)
        return g_bEnabled;
    g_bProbed = true;

    static const GUID INTEROP_DEVICE = {0x2eaa4b89, 0x0107, 0x4bdb, {0x87, 0xf7, 0x0f, 0x54, 0x1c, 0x49, 0x3c, 0xe0}};
    IUnknown*         pInterop = nullptr;
    if (!pDevice || FAILED(pDevice->QueryInterface(INTEROP_DEVICE, reinterpret_cast<void**>(&pInterop))) || !pInterop)
    {
        strInfo = "gra nie dziala przez DXVK";
        return false;
    }
    Drop(pInterop);

    IDirect3D9*                 pD3D = nullptr;
    D3DDEVICE_CREATION_PARAMETERS params{};
    D3DADAPTER_IDENTIFIER9      ident{};
    if (FAILED(pDevice->GetDirect3D(&pD3D)) || FAILED(pDevice->GetCreationParameters(&params)) ||
        FAILED(pD3D->GetAdapterIdentifier(params.AdapterOrdinal, 0, &ident)))
    {
        Drop(pD3D);
        strInfo = "nie znaleziono karty gry";
        return false;
    }
    Drop(pD3D);

    EachAdapter(
        [&](IDXGIAdapter1* pAdapter, const DXGI_ADAPTER_DESC1& desc)
        {
            if (desc.VendorId != ident.VendorId || desc.DeviceId != ident.DeviceId || !Open(pAdapter, g_Device))
                return false;

            ID3D11Texture2D*   pTex11 = nullptr;
            IDirect3DTexture9* pTex9 = nullptr;
            HANDLE             hShared = nullptr;
            const bool         bOk = CreateShared(64, 64, pTex11, hShared) && OpenIn9(pDevice, 64, 64, hShared, pTex9);
            Drop(pTex9);
            Drop(pTex11);
            if (!bOk)
                Close(g_Device);
            return bOk;
        });

    if (!g_Device.pDevice)
    {
        strInfo = std::string("karta nie przyjela wspolnego obrazu: ") + ident.Description;
        return false;
    }

    strInfo = std::string("wlaczone: ") + ident.Description;
    g_bEnabled = true;
    return true;
}

CWebSharedFrames::~CWebSharedFrames()
{
    ReleaseAll();
}

void CWebSharedFrames::ReleaseAll()
{
    ReleaseSlots();
    std::scoped_lock lock(m_Mutex);
    Drop(m_pLast);
    Drop(m_pPopup);
}

void CWebSharedFrames::ReleaseSlots()
{
    ReleaseDevice9();
    std::scoped_lock lock(m_Mutex);
    for (SSlot& slot : m_Slots)
    {
        Drop(slot.pQuery11);
        Drop(slot.pTex11);
        slot.hShared = nullptr;
    }
    m_uiSlotWidth = 0;
    m_uiSlotHeight = 0;
    m_bNeedPush = m_pLast != nullptr;
}

void CWebSharedFrames::ReleaseDevice9()
{
    std::scoped_lock lock(m_Mutex);
    for (SSlot& slot : m_Slots)
    {
        Drop(slot.pQuery9);
        Drop(slot.pTex9);
        slot.eState = EState::Closed;
        slot.ullSeq = 0;
    }
    m_iPresent = -1;
    m_bNeedPush = m_pLast != nullptr;
}

bool CWebSharedFrames::HasImage() const
{
    std::scoped_lock lock(m_Mutex);
    return m_pLast != nullptr;
}

void CWebSharedFrames::Redraw()
{
    std::scoped_lock lock(m_Mutex);
    m_bNeedPush = m_pLast != nullptr;
}

bool CWebSharedFrames::CreateSlots(unsigned int uiWidth, unsigned int uiHeight)
{
    std::scoped_lock lock(g_Mutex);
    for (SSlot& slot : m_Slots)
    {
        D3D11_QUERY_DESC query{D3D11_QUERY_EVENT, 0};
        if (!CreateShared(uiWidth, uiHeight, slot.pTex11, slot.hShared) || FAILED(g_Device.pDevice->CreateQuery(&query, &slot.pQuery11)))
            return false;
        slot.eState = EState::Closed;
        slot.ullSeq = 0;
    }
    m_uiSlotWidth = uiWidth;
    m_uiSlotHeight = uiHeight;
    return true;
}

bool CWebSharedFrames::CopyFrame(HANDLE hTexture, const RECT& visible, ID3D11Texture2D*& pDest)
{
    std::scoped_lock lock(g_Mutex);
    ID3D11Texture2D* pSource = OpenTexture(g_Device, hTexture);
    if (!pSource)
        return false;

    D3D11_TEXTURE2D_DESC source{};
    pSource->GetDesc(&source);
    if (!IsBgra(source.Format))
    {
        pSource->Release();
        return false;
    }

    const D3D11_BOX      box = VisibleBox(visible, source);
    D3D11_TEXTURE2D_DESC dest{};
    if (pDest)
        pDest->GetDesc(&dest);
    if (!pDest || dest.Width != box.right - box.left || dest.Height != box.bottom - box.top)
    {
        Drop(pDest);
        dest = {};
        dest.Width = box.right - box.left;
        dest.Height = box.bottom - box.top;
        dest.MipLevels = 1;
        dest.ArraySize = 1;
        dest.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        dest.SampleDesc.Count = 1;
        dest.Usage = D3D11_USAGE_DEFAULT;
        dest.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(g_Device.pDevice->CreateTexture2D(&dest, nullptr, &pDest)))
        {
            pSource->Release();
            return false;
        }
    }

    g_Device.pContext->CopySubresourceRegion(pDest, 0, 0, 0, 0, pSource, 0, &box);
    pSource->Release();
    return true;
}

bool CWebSharedFrames::OnFrame(HANDLE hTexture, const RECT& visible)
{
    std::scoped_lock lock(m_Mutex);
    if (!CopyFrame(hTexture, visible, m_pLast))
        return false;

    D3D11_TEXTURE2D_DESC desc{};
    m_pLast->GetDesc(&desc);
    m_uiWidth = desc.Width;
    m_uiHeight = desc.Height;
    m_bNeedPush = true;
    Push();

    std::scoped_lock device(g_Mutex);
    g_Device.pContext->Flush();
    return true;
}

bool CWebSharedFrames::OnPopupFrame(HANDLE hTexture, const RECT& visible)
{
    std::scoped_lock lock(m_Mutex);
    if (!CopyFrame(hTexture, visible, m_pPopup))
        return false;
    m_bNeedPush = m_pLast != nullptr;
    Push();

    std::scoped_lock device(g_Mutex);
    g_Device.pContext->Flush();
    return true;
}

void CWebSharedFrames::SetPopup(bool bShown, int x, int y)
{
    std::scoped_lock lock(m_Mutex);
    if (!bShown)
        Drop(m_pPopup);
    m_bPopup = bShown;
    m_iPopupX = x;
    m_iPopupY = y;
    m_bNeedPush = m_pLast != nullptr;
}

void CWebSharedFrames::Push()
{
    if (!m_bNeedPush || !m_pLast || m_uiSlotWidth != m_uiWidth || m_uiSlotHeight != m_uiHeight)
        return;

    SSlot* pBest = nullptr;
    for (int i = 0; i < static_cast<int>(SLOTS); i++)
    {
        SSlot& slot = m_Slots[i];
        if (slot.eState == EState::Closed || slot.eState == EState::Reading || i == m_iPresent)
            continue;
        if (slot.eState == EState::Free)
        {
            pBest = &slot;
            break;
        }
        if (!pBest || slot.ullSeq < pBest->ullSeq)
            pBest = &slot;
    }
    if (!pBest)
        return;

    std::scoped_lock lock(g_Mutex);
    g_Device.pContext->CopyResource(pBest->pTex11, m_pLast);

    if (m_bPopup && m_pPopup)
    {
        D3D11_TEXTURE2D_DESC desc{};
        m_pPopup->GetDesc(&desc);
        const int iLeft = std::max(0, -m_iPopupX), iTop = std::max(0, -m_iPopupY);
        const int iRight = std::min(static_cast<int>(desc.Width), static_cast<int>(m_uiWidth) - m_iPopupX);
        const int iBottom = std::min(static_cast<int>(desc.Height), static_cast<int>(m_uiHeight) - m_iPopupY);
        if (iRight > iLeft && iBottom > iTop)
        {
            const D3D11_BOX box{static_cast<UINT>(iLeft), static_cast<UINT>(iTop), 0, static_cast<UINT>(iRight), static_cast<UINT>(iBottom), 1};
            g_Device.pContext->CopySubresourceRegion(pBest->pTex11, 0, m_iPopupX + iLeft, m_iPopupY + iTop, 0, m_pPopup, 0, &box);
        }
    }

    g_Device.pContext->End(pBest->pQuery11);
    g_Device.pContext->Flush();
    pBest->eState = EState::Writing;
    pBest->ullSeq = ++m_ullSeq;
    m_bNeedPush = false;
}

bool CWebSharedFrames::Update(IDirect3DDevice9* pDevice, unsigned int uiGeneration, unsigned int uiWidth, unsigned int uiHeight)
{
    if (uiGeneration != m_uiGeneration)
    {
        m_uiGeneration = uiGeneration;
        ReleaseDevice9();
    }

    bool bResize = false;
    {
        std::scoped_lock lock(m_Mutex);
        if (!m_pLast)
            return true;
        if (m_uiWidth != uiWidth || m_uiHeight != uiHeight)
            return true;
        bResize = m_uiSlotWidth != m_uiWidth || m_uiSlotHeight != m_uiHeight;
    }
    if (bResize)
        ReleaseSlots();

    std::scoped_lock lock(m_Mutex);
    if (m_uiSlotWidth != m_uiWidth || m_uiSlotHeight != m_uiHeight)
    {
        if (m_uiWidth != uiWidth || m_uiHeight != uiHeight)
            return true;
        if (!CreateSlots(m_uiWidth, m_uiHeight))
            return false;
    }

    for (SSlot& slot : m_Slots)
    {
        if (slot.eState == EState::Closed)
        {
            if (pDevice->TestCooperativeLevel() != D3D_OK)
                return true;
            if (!slot.pTex9 && !OpenIn9(pDevice, m_uiSlotWidth, m_uiSlotHeight, slot.hShared, slot.pTex9))
                return pDevice->TestCooperativeLevel() != D3D_OK;
            if (!slot.pQuery9 && FAILED(pDevice->CreateQuery(D3DQUERYTYPE_EVENT, &slot.pQuery9)))
                return pDevice->TestCooperativeLevel() != D3D_OK;
            slot.pQuery9->Issue(D3DISSUE_END);
            slot.eState = EState::Reading;
        }
        if (slot.eState == EState::Reading)
        {
            BOOL bDone = FALSE;
            if (slot.pQuery9->GetData(&bDone, sizeof(bDone), D3DGETDATA_FLUSH) == S_OK)
                slot.eState = EState::Free;
        }
    }

    Push();

    int iNewest = -1;
    for (int i = 0; i < static_cast<int>(SLOTS); i++)
    {
        SSlot& slot = m_Slots[i];
        if (slot.eState == EState::Writing)
        {
            std::scoped_lock device(g_Mutex);
            BOOL             bDone = FALSE;
            if (g_Device.pContext->GetData(slot.pQuery11, &bDone, sizeof(bDone), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK)
                slot.eState = EState::Ready;
        }
        if (slot.eState == EState::Ready && (iNewest < 0 || slot.ullSeq > m_Slots[iNewest].ullSeq))
            iNewest = i;
    }

    for (int i = 0; i < static_cast<int>(SLOTS); i++)
        if (i != iNewest && m_Slots[i].eState == EState::Ready)
            m_Slots[i].eState = EState::Free;

    if (iNewest >= 0 && m_Slots[iNewest].ullSeq <= m_ullShown)
    {
        m_Slots[iNewest].eState = EState::Free;
        iNewest = -1;
    }
    m_iPresent = iNewest;
    return true;
}

bool CWebSharedFrames::Present(IDirect3DDevice9* pDevice, IDirect3DSurface9* pTarget)
{
    std::scoped_lock lock(m_Mutex);
    if (m_iPresent < 0)
        return false;

    SSlot& slot = m_Slots[m_iPresent];
    m_iPresent = -1;

    IDirect3DSurface9* pSource = nullptr;
    if (slot.eState != EState::Ready || !slot.pTex9 || FAILED(slot.pTex9->GetSurfaceLevel(0, &pSource)))
        return false;

    const HRESULT hr = pDevice->StretchRect(pSource, nullptr, pTarget, nullptr, D3DTEXF_NONE);
    pSource->Release();
    if (FAILED(hr))
    {
        slot.eState = EState::Free;
        m_bNeedPush = true;
        return false;
    }

    slot.pQuery9->Issue(D3DISSUE_END);
    slot.eState = EState::Reading;
    m_ullShown = slot.ullSeq;
    return true;
}

bool CWebSharedFrames::ReadBack(HANDLE hTexture, const RECT& visible, std::vector<BYTE>& out, int& iWidth, int& iHeight)
{
    std::scoped_lock lock(g_Mutex);
    SDevice*         pDevice = &g_Device;
    ID3D11Texture2D* pSource = OpenTexture(g_Device, hTexture);
    if (!pSource)
    {
        pDevice = &g_ReadDevice;
        pSource = OpenTexture(g_ReadDevice, hTexture);
    }
    if (!pSource)
    {
        EachAdapter(
            [&](IDXGIAdapter1* pAdapter, const DXGI_ADAPTER_DESC1&)
            {
                Close(g_ReadDevice);
                if (!Open(pAdapter, g_ReadDevice))
                    return false;
                pSource = OpenTexture(g_ReadDevice, hTexture);
                return pSource != nullptr;
            });
    }
    if (!pSource)
        return false;

    D3D11_TEXTURE2D_DESC source{};
    pSource->GetDesc(&source);
    const bool bSwap = IsRgba(source.Format);
    if (!bSwap && !IsBgra(source.Format))
    {
        pSource->Release();
        return false;
    }

    const D3D11_BOX      box = VisibleBox(visible, source);
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = box.right - box.left;
    desc.Height = box.bottom - box.top;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = source.Format;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    ID3D11Texture2D*         pStaging = nullptr;
    D3D11_MAPPED_SUBRESOURCE map{};
    bool                     bOk = SUCCEEDED(pDevice->pDevice->CreateTexture2D(&desc, nullptr, &pStaging));
    if (bOk)
    {
        pDevice->pContext->CopySubresourceRegion(pStaging, 0, 0, 0, 0, pSource, 0, &box);
        bOk = SUCCEEDED(pDevice->pContext->Map(pStaging, 0, D3D11_MAP_READ, 0, &map));
    }
    if (bOk)
    {
        iWidth = static_cast<int>(desc.Width);
        iHeight = static_cast<int>(desc.Height);
        const size_t pitch = static_cast<size_t>(desc.Width) * 4;
        out.resize(pitch * desc.Height);
        for (UINT y = 0; y < desc.Height; y++)
        {
            BYTE* pRow = out.data() + y * pitch;
            memcpy(pRow, static_cast<const BYTE*>(map.pData) + static_cast<size_t>(y) * map.RowPitch, pitch);
            if (bSwap)
                for (UINT x = 0; x < desc.Width; x++)
                    std::swap(pRow[x * 4], pRow[x * 4 + 2]);
        }
        pDevice->pContext->Unmap(pStaging, 0);
    }
    Drop(pStaging);
    pSource->Release();
    return bOk;
}
