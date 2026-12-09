/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *               (Shared logic for modifications)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CWebView.cpp
 *  PURPOSE:     Web view class
 *
 *****************************************************************************/
#include "StdInc.h"
#include "CWebView.h"
#include "CAjaxResourceHandler.h"
#include <cef3/cef/include/cef_parser.h>
#include <cef3/cef/include/cef_task.h>
#include "CWebDevTools.h"
#include <chrono>
#include <utility>

namespace
{
    const int CEF_PIXEL_STRIDE = 4;

    std::atomic<long long> g_llGameTicks{0};
    std::atomic<long long> g_llCefTicks{0};
    std::atomic<int>       g_iSharedFrames{0};
    std::atomic<int>       g_iCopiedFrames{0};
    std::atomic<int>       g_iReadBackFrames{0};
    int                    g_iGameFrames = 0;
    long long              g_llStatsStart = 0;

    long long Ticks()
    {
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }

    struct STimed
    {
        std::atomic<long long>& total;
        const long long         start = Ticks();
        ~STimed() { total += Ticks() - start; }
    };
}

SString CWebView::GetPaintStats()
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    const long long now = Ticks();
    const double    seconds = g_llStatsStart ? static_cast<double>(now - g_llStatsStart) / frequency.QuadPart : 0.0;
    const double    toMs = 1000.0 / frequency.QuadPart;
    const int       frames = g_iGameFrames;
    const double    game = static_cast<double>(g_llGameTicks.exchange(0)) * toMs;
    const double    cef = static_cast<double>(g_llCefTicks.exchange(0)) * toMs;
    const int       shared = g_iSharedFrames.exchange(0), copied = g_iCopiedFrames.exchange(0), readBack = g_iReadBackFrames.exchange(0);
    g_iGameFrames = 0;
    g_llStatsStart = now;
    if (seconds <= 0.0 || frames <= 0)
        return "CEF: pomiar rozpoczety, wpisz komende jeszcze raz po kilku sekundach";
    return SString("CEF %.1f s: tryb %s, obrazy z karty %d, kopiowane %d, odczyt z karty %d, watek gry %.3f ms na klatke, watek CEF %.2f ms na sekunde", seconds,
                   CWebSharedFrames::IsEnabled() ? "karta" : "kopiowanie", shared, copied, readBack, game / frames, cef / seconds);
}

void CWebView::CountFrame()
{
    g_iGameFrames++;
}

CWebView::CWebView(bool bIsLocal, CWebBrowserItem* pWebBrowserRenderItem, bool bTransparent)
{
    m_pEventTarget = std::make_shared<FEventTarget>();
    m_bIsLocal = bIsLocal;
    m_bIsTransparent = bTransparent;
    m_pWebBrowserRenderItem = pWebBrowserRenderItem;
    if (m_pWebBrowserRenderItem)
        m_pWebBrowserRenderItem->AddRef();

    m_pEventsInterface = nullptr;
    m_bIsRenderingPaused = false;
    m_bBeingDestroyed = false;
    m_fVolume = 1.0f;
    memset(m_mouseButtonStates, 0, sizeof(m_mouseButtonStates));

    // Initialise properties
    m_Properties["mobile"] = "0";
}

CWebView::~CWebView()
{
    m_bBeingDestroyed = true;

    if (m_pEventTarget)
        m_pEventTarget->Clear(m_pEventsInterface);

    if (IsMainThread())
    {
        if (auto pWebCore = g_pCore->GetWebCore(); pWebCore)
        {
            if (pWebCore->GetFocusedWebView() == this)
                pWebCore->SetFocusedWebView(nullptr);
        }
    }

    if (m_pWebBrowserRenderItem && IsMainThread())
    {
        m_pWebBrowserRenderItem->m_pfnDeviceLost = nullptr;
        m_pWebBrowserRenderItem->m_pDeviceLostArg = nullptr;
        m_pWebBrowserRenderItem->Release();
        m_pWebBrowserRenderItem = nullptr;
    }

    // Make sure we don't dead lock the CEF render thread
    ResumeCefThread();

    // Clean up AJAX handlers to prevent accumulation
    m_AjaxHandlers.clear();

    // Break circular reference: ensure browser reference is cleared
    // This is to prevent memory leaks from CWebView <-> CefBrowser cycles
    if (m_pWebView)
    {
        // Stop any loading immediately
        m_pWebView->StopLoad();


        // Notify that the browser is hidden and lost focus to release rendering resources
        m_pWebView->GetHost()->WasHidden(true);
        m_pWebView->GetHost()->SetFocus(false);

        // Force close the browser host to ensure the renderer process terminates immediately
        m_pWebView->GetHost()->CloseBrowser(true);
        SetCefBrowser(nullptr);
    }

    OutputDebugLine("CWebView::~CWebView");
}

void CWebView::SetWebBrowserEvents(CWebBrowserEventsInterface* pInterface)
{
    m_pEventsInterface = pInterface;

    if (m_pEventTarget)
        m_pEventTarget->Assign(pInterface);
}

void CWebView::ClearWebBrowserEvents(CWebBrowserEventsInterface* pInterface)
{
    if (m_pEventTarget)
        m_pEventTarget->Clear(pInterface);

    if (m_pEventsInterface == pInterface)
        m_pEventsInterface = nullptr;
}

void CWebView::QueueBrowserEvent(const char* name, std::function<void(CWebBrowserEventsInterface*)>&& fn)
{
    auto target = m_pEventTarget;
    if (!target)
        return;

    const auto token = target->CreateDispatchToken();

    g_pCore->GetWebCore()->AddEventToEventQueue(
        [target, token, fn = std::move(fn)]() mutable
        {
            if (!target)
                return;

            target->Dispatch(token, fn);
        },
        this, name);
}

namespace
{
    int GetMonitorRefreshRate()
    {
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);

        MONITORINFOEXW info{};
        info.cbSize = sizeof(info);
        HMONITOR monitor = MonitorFromWindow(g_pCore->GetHookedWindow(), MONITOR_DEFAULTTOPRIMARY);
        if (monitor && GetMonitorInfoW(monitor, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1)
            return static_cast<int>(mode.dmDisplayFrequency);

        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1)
            return static_cast<int>(mode.dmDisplayFrequency);

        return 60;
    }
}

void CWebView::Initialise()
{
    // Initialise the web session (which holds the actual settings) in in-memory mode
    CefBrowserSettings browserSettings;
    browserSettings.windowless_frame_rate = GetMonitorRefreshRate();
    browserSettings.javascript_access_clipboard = cef_state_t::STATE_DISABLED;
    browserSettings.javascript_dom_paste = cef_state_t::STATE_DISABLED;
    browserSettings.webgl = cef_state_t::STATE_ENABLED;

    if (!m_bIsLocal)
    {
        const auto pWebCore = g_pCore->GetWebCore();
        const bool bEnabledJavascript = pWebCore ? pWebCore->GetRemoteJavascriptEnabled() : false;
        browserSettings.javascript = bEnabledJavascript ? cef_state_t::STATE_ENABLED : cef_state_t::STATE_DISABLED;
    }

    // Set background color to opaque white if transparency is disabled
    if (!m_bIsTransparent)
        browserSettings.background_color = 0xffffffff;

    CefWindowInfo windowInfo;
    windowInfo.SetAsWindowless(g_pCore->GetHookedWindow());

#ifndef MTA_MAETRO
    bool bShared = false;
    g_pCore->GetCVars()->Get("browser_gpu_panels", bShared);
    if (bShared && m_pWebBrowserRenderItem && g_pCore->GetWebCore() && g_pCore->GetWebCore()->GetGPUEnabled())
    {
        std::string strInfo;
        const bool  bEnabled = CWebSharedFrames::Probe(m_pWebBrowserRenderItem->m_pDevice, strInfo);
        if (!strInfo.empty())
            WriteDebugEvent(SString("CM Turbo: panele prosto z karty, %s", strInfo.c_str()));
        windowInfo.shared_texture_enabled = bEnabled;
    }

    if (m_pWebBrowserRenderItem)
    {
        m_pWebBrowserRenderItem->m_pDeviceLostArg = this;
        m_pWebBrowserRenderItem->m_pfnDeviceLost = [](void* pArg) { static_cast<CWebView*>(pArg)->m_Shared.ReleaseDevice9(); };
    }
#endif

    CefBrowserHost::CreateBrowser(windowInfo, this, "", browserSettings, nullptr, nullptr);
}

void CWebView::CloseBrowser()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    // CefBrowserHost::CloseBrowser calls the destructor after the browser has been destroyed
    m_bBeingDestroyed = true;

    // Make sure we don't dead lock the CEF render thread
    ResumeCefThread();

    // Clear AJAX handlers early to prevent late event processing
    m_AjaxHandlers.clear();

    if (pBrowser)
    {
        // Stop any loading immediately
        pBrowser->StopLoad();


        // Notify that the browser is hidden and lost focus to release rendering resources
        pBrowser->GetHost()->WasHidden(true);
        pBrowser->GetHost()->SetFocus(false);

        pBrowser->GetHost()->CloseBrowser(true);
        SetCefBrowser(nullptr);
    }
}

void CWebView::DetachRenderItem()
{
    if (!IsMainThread())
        return;

    m_Shared.ReleaseSlots();

    {
        std::scoped_lock lock(m_RenderData.dataMutex);

        if (m_pWebBrowserRenderItem)
        {
            m_pWebBrowserRenderItem->m_pfnDeviceLost = nullptr;
            m_pWebBrowserRenderItem->m_pDeviceLostArg = nullptr;
            m_pWebBrowserRenderItem->Release();
            m_pWebBrowserRenderItem = nullptr;
        }

        m_RenderData.changed = false;
        m_RenderData.popupShown = false;
        m_RenderData.buffer = nullptr;
        m_RenderData.dirtyRects.clear();
        m_RenderData.popupBuffer.reset();
        m_RenderData.cefThreadState = ECefThreadState::Running;
    }

    m_RenderData.cefThreadCv.notify_all();
}

bool CWebView::LoadURL(const SString& strURL, bool bFilterEnabled, const SString& strPostData, bool bURLEncoded)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    CefURLParts urlParts;
    if (strURL.empty() || !CefParseURL(strURL, urlParts))
        return false;  // Invalid URL

    // Are we allowed to browse this website?
    if (bFilterEnabled)
    {
        auto pWebCore = g_pCore->GetWebCore();
        if (pWebCore && pWebCore->GetDomainState(UTF16ToMbUTF8(urlParts.host.str), true) != eURLState::WEBPAGE_ALLOWED)
            return false;
    }

    // Load it!
    auto pFrame = pBrowser->GetMainFrame();
    if (strPostData.empty())
    {
        pFrame->LoadURL(strURL);
    }
    else
    {
        // Load URL first, see https://bitbucket.org/chromiumembedded/cef/issue/579
        pFrame->LoadURL("about:blank");

        // Perform HTTP POST
        auto request = CefRequest::Create();
        auto postData = CefPostData::Create();
        auto postDataElement = CefPostDataElement::Create();
        postDataElement->SetToBytes(strPostData.size(), strPostData.c_str());
        postData->AddElement(postDataElement);

        if (bURLEncoded)
        {
            CefRequest::HeaderMap headerMap;
            headerMap.insert(std::make_pair("Content-Type", "application/x-www-form-urlencoded"));
            headerMap.insert(std::make_pair("Content-Length", std::to_string(strPostData.size())));
            // headerMap.insert ( std::make_pair ( "Connection", "close" ) );
            request->SetHeaderMap(headerMap);
        }

        request->SetURL(strURL);
        request->SetMethod("POST");
        request->SetPostData(postData);
        pFrame->LoadRequest(request);
    }

    return true;
}

bool CWebView::IsLoading()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    return pBrowser->IsLoading();
}

SString CWebView::GetURL()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return "";

    return UTF16ToMbUTF8(pBrowser->GetMainFrame()->GetURL());
}

const SString& CWebView::GetTitle()
{
    return m_CurrentTitle;
}

void CWebView::SetRenderingPaused(bool bPaused)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (pBrowser)
    {
        pBrowser->GetHost()->WasHidden(bPaused);
        m_bIsRenderingPaused = bPaused;

        if (bPaused)
        {
            m_Shared.ReleaseSlots();

            // Free memory held by render data when paused
            std::lock_guard<std::mutex> lock{m_RenderData.dataMutex};
            m_RenderData.changed = false;
            m_RenderData.popupShown = false;
            m_RenderData.buffer = nullptr;
            m_RenderData.dirtyRects.clear();
            m_RenderData.dirtyRects.shrink_to_fit();
            m_RenderData.popupBuffer.reset();

            // Release any waiting CEF thread
            m_RenderData.cefThreadState = ECefThreadState::Running;
            m_RenderData.cefThreadCv.notify_all();
        }
    }
}

const bool CWebView::GetRenderingPaused() const
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    return pBrowser ? m_bIsRenderingPaused : false;
}

void CWebView::Focus(bool state)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (pBrowser)
        pBrowser->GetHost()->SetFocus(state);

    auto pWebCore = g_pCore->GetWebCore();
    if (!pWebCore)
        return;

    if (state)
        pWebCore->SetFocusedWebView(this);
    else if (pWebCore->GetFocusedWebView() == this)
        pWebCore->SetFocusedWebView(nullptr);
}

void CWebView::ClearTexture()
{
    if (!m_pWebBrowserRenderItem) [[unlikely]]
        return;

    auto* const pD3DSurface = m_pWebBrowserRenderItem->m_pD3DRenderTargetSurface;
    if (!pD3DSurface) [[unlikely]]
        return;

    D3DSURFACE_DESC SurfaceDesc;
    if (FAILED(pD3DSurface->GetDesc(&SurfaceDesc))) [[unlikely]]
        return;

    if (m_pWebBrowserRenderItem->m_bShared)
    {
        m_pWebBrowserRenderItem->m_pDevice->ColorFill(pD3DSurface, nullptr, 0xFFFFFFFF);
        return;
    }

    D3DLOCKED_RECT LockedRect;
    if (SUCCEEDED(pD3DSurface->LockRect(&LockedRect, nullptr, D3DLOCK_DISCARD)))
    {
        // Check for integer overflow in size calculation: height * pitch must fit in size_t
        // Ensure both are positive and that multiplication won't overflow
        if (SurfaceDesc.Height > 0 && LockedRect.Pitch > 0 && static_cast<size_t>(SurfaceDesc.Height) <= SIZE_MAX / static_cast<size_t>(LockedRect.Pitch))
            [[likely]]
        {
            const auto memsetSize = static_cast<size_t>(SurfaceDesc.Height) * static_cast<size_t>(LockedRect.Pitch);
            std::memset(LockedRect.pBits, 0xFF, memsetSize);
        }
        pD3DSurface->UnlockRect();
    }
}

bool CWebView::UpdateShared()
{
    if (!m_bSharedActive || !m_pWebBrowserRenderItem || m_bBeingDestroyed)
        return false;

    CWebBrowserItem* const pItem = m_pWebBrowserRenderItem;
    if (pItem->m_bDeviceLost || (m_bIsRenderingPaused && m_uiSharedGeneration == pItem->m_uiGeneration))
        return true;

    if (!m_Shared.Update(pItem->m_pDevice, pItem->m_uiGeneration, pItem->m_uiSizeX, pItem->m_uiSizeY))
    {
        WriteDebugEvent("CM Turbo: panele prosto z karty wylaczone, karta nie otworzyla obrazu");
        CWebSharedFrames::Disable();
        m_bSharedFailed = true;
        m_bSharedActive = false;
        m_Shared.ReleaseSlots();
        if (const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser(); pBrowser)
            pBrowser->GetHost()->Invalidate(CefBrowserHost::PaintElementType::PET_VIEW);
        return false;
    }

    if (m_Shared.HasNewFrame() && pItem->SetShared(true) && m_Shared.Present(pItem->m_pDevice, pItem->m_pD3DRenderTargetSurface))
    {
        m_uiSharedGeneration = pItem->m_uiGeneration;
        g_iSharedFrames++;
    }
    return true;
}

void CWebView::Redraw()
{
    m_Shared.Redraw();
}

void CWebView::UpdateTexture()
{
    const STimed timed{g_llGameTicks};
    if (UpdateShared())
        return;

    const std::scoped_lock lock(m_RenderData.dataMutex);

    m_RenderData.cefThreadState = ECefThreadState::Running;

    if (!m_pWebBrowserRenderItem || m_bBeingDestroyed) [[unlikely]]
    {
        m_RenderData.changed = false;
        return;
    }

    if (!m_pWebBrowserRenderItem->m_pD3DRenderTargetSurface && !m_pWebBrowserRenderItem->m_bShared) [[unlikely]]
        return;

    const bool bPopup = m_RenderData.popupShown && m_RenderData.popupBuffer;
    if (!m_RenderData.changed && !bPopup)
        return;

    const int width = m_RenderData.width;
    const int height = m_RenderData.height;
    if (!m_RenderData.buffer || width <= 0 || height <= 0 || width != static_cast<int>(m_pWebBrowserRenderItem->m_uiSizeX) ||
        height != static_cast<int>(m_pWebBrowserRenderItem->m_uiSizeY)) [[unlikely]]
        return;

    if (m_pWebBrowserRenderItem->m_bShared)
    {
        if (!m_pWebBrowserRenderItem->SetShared(false))
            return;
        m_RenderData.fullDirty = true;
    }
    auto* const pTarget = m_pWebBrowserRenderItem->m_pD3DRenderTargetSurface;
    if (!pTarget) [[unlikely]]
        return;

    RECT rc = {0, 0, width, height};
    bool bFull = m_RenderData.fullDirty || bPopup || !m_RenderData.dirtyValid;
    if (!bFull)
    {
        const CefRect& d = m_RenderData.dirty;
        const long long area = static_cast<long long>(d.width) * d.height;
        const long long full = static_cast<long long>(width) * height;
        if (d.width <= 0 || d.height <= 0 || area * 2 >= full)
            bFull = true;
        else
            rc = {d.x, d.y, d.x + d.width, d.y + d.height};
    }

    D3DLOCKED_RECT LockedRect;
    if (FAILED(pTarget->LockRect(&LockedRect, bFull ? nullptr : &rc, 0))) [[unlikely]]
        return;

    auto* const       destData = static_cast<byte*>(LockedRect.pBits);
    const auto* const sourceData = m_RenderData.buffer.get();
    const size_t      sourcePitch = static_cast<size_t>(width) * CEF_PIXEL_STRIDE;
    const size_t      destPitch = static_cast<size_t>(LockedRect.Pitch);
    const size_t      rowBytes = static_cast<size_t>(rc.right - rc.left) * CEF_PIXEL_STRIDE;

    if (LockedRect.Pitch > 0 && destPitch >= rowBytes) [[likely]]
    {
        if (bFull && destPitch == sourcePitch)
        {
            std::memcpy(destData, sourceData, sourcePitch * static_cast<size_t>(height));
        }
        else
        {
            for (int y = rc.top; y < rc.bottom; ++y)
                std::memcpy(destData + static_cast<size_t>(y - rc.top) * destPitch,
                            sourceData + static_cast<size_t>(y) * sourcePitch + static_cast<size_t>(rc.left) * CEF_PIXEL_STRIDE, rowBytes);
        }

        if (bPopup)
        {
            const CefRect& p = m_RenderData.popupRect;
            if (p.x >= 0 && p.y >= 0 && p.width > 0 && p.height > 0 && p.x <= width - p.width && p.y <= height - p.height)
            {
                const size_t popupPitch = static_cast<size_t>(p.width) * CEF_PIXEL_STRIDE;
                for (int y = 0; y < p.height; ++y)
                    std::memcpy(destData + static_cast<size_t>(p.y + y) * destPitch + static_cast<size_t>(p.x) * CEF_PIXEL_STRIDE,
                                m_RenderData.popupBuffer.get() + static_cast<size_t>(y) * popupPitch, popupPitch);
            }
        }
    }

    pTarget->UnlockRect();
    g_iCopiedFrames++;

    m_RenderData.changed = false;
    m_RenderData.dirtyValid = false;
    m_RenderData.fullDirty = false;
}

void CWebView::ExecuteJavascript(const SString& strJavascriptCode)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (pBrowser)
        pBrowser->GetMainFrame()->ExecuteJavaScript(strJavascriptCode, "", 0);
}

bool CWebView::SetProperty(const SString& strKey, const SString& strValue)
{
    if (strKey == "mobile" && (strValue == "0" || strValue == "1"))
    {
    }
    else
        return false;

    m_Properties[strKey] = strValue;
    return true;
}

bool CWebView::GetProperty(const SString& strKey, SString& outValue)
{
    auto iter = m_Properties.find(strKey);
    if (iter == m_Properties.end())
        return false;

    outValue = iter->second;
    return true;
}

void CWebView::InjectMouseMove(int iPosX, int iPosY)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    CefMouseEvent mouseEvent;
    mouseEvent.x = iPosX;
    mouseEvent.y = iPosY;

    // Set modifiers from mouse states (yeah, using enum values as indices isn't best practise, but it's the easiest solution here)
    if (m_mouseButtonStates[BROWSER_MOUSEBUTTON_LEFT])
        mouseEvent.modifiers |= EVENTFLAG_LEFT_MOUSE_BUTTON;
    if (m_mouseButtonStates[BROWSER_MOUSEBUTTON_MIDDLE])
        mouseEvent.modifiers |= EVENTFLAG_MIDDLE_MOUSE_BUTTON;
    if (m_mouseButtonStates[BROWSER_MOUSEBUTTON_RIGHT])
        mouseEvent.modifiers |= EVENTFLAG_RIGHT_MOUSE_BUTTON;

    pBrowser->GetHost()->SendMouseMoveEvent(mouseEvent, false);

    m_vecMousePosition.x = iPosX;
    m_vecMousePosition.y = iPosY;
}

void CWebView::InjectMouseDown(eWebBrowserMouseButton mouseButton, int count)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    CefMouseEvent mouseEvent;
    mouseEvent.x = m_vecMousePosition.x;
    mouseEvent.y = m_vecMousePosition.y;

    // Save mouse button states
    m_mouseButtonStates[static_cast<int>(mouseButton)] = true;

    pBrowser->GetHost()->SendMouseClickEvent(mouseEvent, static_cast<CefBrowserHost::MouseButtonType>(mouseButton), false, count);
}

void CWebView::InjectMouseUp(eWebBrowserMouseButton mouseButton)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    CefMouseEvent mouseEvent;
    mouseEvent.x = m_vecMousePosition.x;
    mouseEvent.y = m_vecMousePosition.y;

    // Save mouse button states
    m_mouseButtonStates[static_cast<int>(mouseButton)] = false;

    pBrowser->GetHost()->SendMouseClickEvent(mouseEvent, static_cast<CefBrowserHost::MouseButtonType>(mouseButton), true, 1);
}

void CWebView::InjectMouseWheel(int iScrollVert, int iScrollHorz)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    CefMouseEvent mouseEvent;
    mouseEvent.x = m_vecMousePosition.x;
    mouseEvent.y = m_vecMousePosition.y;

    pBrowser->GetHost()->SendMouseWheelEvent(mouseEvent, iScrollHorz, iScrollVert);
}

void CWebView::InjectKeyboardEvent(const CefKeyEvent& keyEvent)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (pBrowser)
        pBrowser->GetHost()->SendKeyEvent(keyEvent);
}

bool CWebView::SetAudioVolume(float fVolume)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    // NOTE: Keep this function thread-safe
    if (!pBrowser || fVolume < 0.0f || fVolume > 1.0f)
        return false;

    // Since the necessary interfaces of the core audio API were introduced in Win7, we've to fallback to HTML5 audio
    SString strJSCode(
        "function mta_adjustAudioVol(elem, vol) { elem.volume = vol; elem.onvolumechange = function() { if (Math.abs(elem.volume - vol) >= 0.001) elem.volume "
        "= vol; } }"
        "var tags = document.getElementsByTagName('audio'); for (var i = 0; i<tags.length; ++i) { mta_adjustAudioVol(tags[i], %f); }"
        "tags = document.getElementsByTagName('video'); for (var i = 0; i<tags.length; ++i) { mta_adjustAudioVol(tags[i], %f); }",
        fVolume, fVolume);

    // Note: GetFrameNames is deprecated, but no modern alternative exists for audio volume control
    // This is a legacy thing that works with CEF3
    std::vector<CefString> frameNames;
    pBrowser->GetFrameNames(frameNames);

    for (auto& name : frameNames)
    {
#ifdef MTA_MAETRO
        auto frame = pBrowser->GetFrame(name);
#else
        auto frame = pBrowser->GetFrameByName(name);
#endif
        if (frame)
            frame->ExecuteJavaScript(strJSCode, "", 0);
    }
    m_fVolume = fVolume;
    return true;
}

void CWebView::GetSourceCode(const std::function<void(const std::string& code)>& callback)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    class MyStringVisitor : public CefStringVisitor
    {
    private:
        CefRefPtr<CWebView>                     webView;
        std::function<void(const std::string&)> callback;

    public:
        MyStringVisitor(CWebView* webView_, const std::function<void(const std::string&)>& callback_) : webView(webView_), callback(callback_) {}

        virtual void Visit(const CefString& code) override
        {
            // Check if webview is being destroyed to prevent UAF
            if (webView->IsBeingDestroyed())
                return;

            // Limit to 2MiB for now to prevent freezes (TODO: Optimize that and increase later)
            if (code.size() <= 2097152)
            {
                // Call callback on main thread
                g_pCore->GetWebCore()->AddEventToEventQueue(std::bind(callback, code), webView.get(), "GetSourceCode_Visit");
            }
        }

        IMPLEMENT_REFCOUNTING(MyStringVisitor);
    };

    CefRefPtr<CefStringVisitor> visitor{new MyStringVisitor(this, callback)};
    pBrowser->GetMainFrame()->GetSource(visitor);
}

void CWebView::Resize(const CVector2D& size)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    // Validate render item exists
    if (!m_pWebBrowserRenderItem) [[unlikely]]
        return;

    // Resize underlying texture
    m_pWebBrowserRenderItem->Resize(size);
    m_Shared.Redraw();

    // Send resize event to CEF
    if (pBrowser)
        pBrowser->GetHost()->WasResized();

    ResumeCefThread();
}

CVector2D CWebView::GetSize()
{
    if (!m_pWebBrowserRenderItem) [[unlikely]]
        return CVector2D(0.0f, 0.0f);

    return CVector2D(static_cast<float>(m_pWebBrowserRenderItem->m_uiSizeX), static_cast<float>(m_pWebBrowserRenderItem->m_uiSizeY));
}

bool CWebView::GetFullPathFromLocal(SString& strPath)
{
    bool result = false;

    g_pCore->GetWebCore()->WaitForTask(
        [&](bool aborted)
        {
            if (aborted)
                return;

            auto* events = m_pEventsInterface;
            if (!events)
                return;

            result = events->Events_OnResourcePathCheck(strPath);
        },
        this);

    return result;
}

bool CWebView::RegisterAjaxHandler(const SString& strURL)
{
    auto [iter, inserted] = m_AjaxHandlers.insert(strURL);
    return inserted;
}

bool CWebView::UnregisterAjaxHandler(const SString& strURL)
{
    return m_AjaxHandlers.erase(strURL) == 1;
}

bool CWebView::HasAjaxHandler(const SString& strURL)
{
    auto iterCB = m_AjaxHandlers.find(strURL);
    return iterCB != m_AjaxHandlers.end();
}

void CWebView::HandleAjaxRequest(const SString& strURL, CAjaxResourceHandler* pHandler)
{
    // Only queue event if not being destroyed to prevent UAF
    if (!m_bBeingDestroyed)
    {
        QueueBrowserEvent("AjaxResourceRequest",
                          [handler = pHandler, url = strURL](CWebBrowserEventsInterface* iface) { iface->Events_OnAjaxRequest(handler, url); });
    }
}

bool CWebView::ToggleDevTools(bool visible)
{
    if (visible)
        return CWebDevTools::Show(this);

    return CWebDevTools::Close(this);
}

bool CWebView::VerifyFile(const SString& strPath, CBuffer& outFileData)
{
    bool result = false;

    g_pCore->GetWebCore()->WaitForTask(
        [&](bool aborted)
        {
            if (aborted)
                return;

            auto* events = m_pEventsInterface;
            if (!events)
                return;

            result = events->Events_OnResourceFileCheck(strPath, outFileData);
        },
        this);

    return result;
}

bool CWebView::CanGoBack()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    return pBrowser->CanGoBack();
}

bool CWebView::CanGoForward()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    return pBrowser->CanGoForward();
}

bool CWebView::GoBack()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    if (!pBrowser->CanGoBack())
        return false;

    pBrowser->GoBack();
    return true;
}

bool CWebView::GoForward()
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return false;

    if (!pBrowser->CanGoForward())
        return false;

    pBrowser->GoForward();
    return true;
}

void CWebView::Refresh(bool bIgnoreCache)
{
    const CefRefPtr<CefBrowser> pBrowser = GetCefBrowser();
    if (!pBrowser)
        return;

    if (bIgnoreCache)
    {
        pBrowser->ReloadIgnoreCache();
    }
    else
    {
        pBrowser->Reload();
    }
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefClient::OnProcessMessageReceived            //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefClient.html#OnProcessMessageReceived(CefRefPtr%3CCefBrowser%3E,CefProcessId,CefRefPtr%3CCefProcessMessage%3E)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
bool CWebView::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefProcessId source_process,
                                        CefRefPtr<CefProcessMessage> message)
{
    if (m_bBeingDestroyed)
        return false;

    CefRefPtr<CefListValue> argList = message->GetArgumentList();
    if (message->GetName() == "TriggerLuaEvent")
    {
        if (!m_bIsLocal)
            return true;

        // Get event name
        CefString eventName = argList->GetString(0);

        // Get number of arguments from IPC process message
        int numArgs = argList->GetInt(1);

        // Get args
        std::vector<std::string> args;
        for (int i = 2; i < numArgs + 2; ++i)
        {
            args.push_back(argList->GetString(i));
        }

        // Queue event to run on the main thread
        QueueBrowserEvent("OnProcessMessageReceived1", [eventNameStr = SString(eventName), args = std::move(args)](CWebBrowserEventsInterface* iface) mutable
                          { iface->Events_OnTriggerEvent(eventNameStr, args); });

        // The message was handled
        return true;
    }
    if (message->GetName() == "InputFocus")
    {
        // Retrieve arguments from process message
        m_bHasInputFocus = argList->GetBool(0);

        // Queue event to run on the main thread
        QueueBrowserEvent("OnProcessMessageReceived2",
                          [focus = m_bHasInputFocus](CWebBrowserEventsInterface* iface) { iface->Events_OnInputFocusChanged(focus); });
    }

    // The message wasn't handled
    return false;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRenderHandler::GetViewRect                  //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRenderHandler.html#GetViewRect(CefRefPtr%3CCefBrowser%3E,CefRect&) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect)
{
    rect.x = 0;
    rect.y = 0;

    const std::scoped_lock lock(m_RenderData.dataMutex);

    if (m_bBeingDestroyed || !m_pWebBrowserRenderItem) [[unlikely]]
    {
        rect.width = 1;
        rect.height = 1;
        return;
    }

    rect.width = static_cast<int>(m_pWebBrowserRenderItem->m_uiSizeX);
    rect.height = static_cast<int>(m_pWebBrowserRenderItem->m_uiSizeY);
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRenderHandler::OnPopupShow                  //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRenderHandler.html#OnPopupShow(CefRefPtr<CefBrowser>,bool) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnPopupShow(CefRefPtr<CefBrowser> browser, bool show)
{
    std::lock_guard<std::mutex> lock{m_RenderData.dataMutex};
    m_RenderData.popupShown = show;
    m_Shared.SetPopup(show, m_RenderData.popupRect.x, m_RenderData.popupRect.y);

    // Free popup buffer memory if hidden
    if (!show)
        m_RenderData.popupBuffer.reset();

    m_RenderData.fullDirty = true;
    m_RenderData.changed = true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRenderHandler::OnPopupSize                  //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRenderHandler.html#OnPopupSize(CefRefPtr<CefBrowser>,constCefRect&) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnPopupSize(CefRefPtr<CefBrowser> browser, const CefRect& rect)
{
    std::lock_guard<std::mutex> lock{m_RenderData.dataMutex};

    // If dimensions change, the current popup buffer is no longer valid for the new size
    // We must release it to prevent UpdateTexture from reading past the end of the buffer
    // using the new (larger) dimensions
    if (m_RenderData.popupRect.width != rect.width || m_RenderData.popupRect.height != rect.height)
    {
        m_RenderData.popupBuffer.reset();
    }

    // Update rect
    m_RenderData.popupRect = rect;
    m_Shared.SetPopup(m_RenderData.popupShown, rect.x, rect.y);
    m_RenderData.fullDirty = true;
    m_RenderData.changed = true;

    // Note: Don't allocate buffer here - OnPaint may provide different dimensions
    // Buffer allocation moved to OnPaint to prevent dimension mismatch
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRenderHandler::OnPaint                      //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRenderHandler.html#OnPaint(CefRefPtr%3CCefBrowser%3E,PaintElementType,constRectList&,constvoid*,int,int)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnPaint(CefRefPtr<CefBrowser> browser, CefRenderHandler::PaintElementType paintType, const CefRenderHandler::RectList& dirtyRects,
                       const void* buffer, int width, int height)
{
    const STimed timed{g_llCefTicks};
    if (paintType == PET_VIEW)
        m_bSharedActive = false;
    PaintBuffer(paintType, dirtyRects, buffer, width, height);
}

#ifndef MTA_MAETRO
void CWebView::OnAcceleratedPaint(CefRefPtr<CefBrowser> browser, CefRenderHandler::PaintElementType paintType, const CefRenderHandler::RectList& dirtyRects,
                                  const CefAcceleratedPaintInfo& info)
{
    if (m_bBeingDestroyed || !info.shared_texture_handle) [[unlikely]]
        return;

    const STimed timed{g_llCefTicks};
    const auto&  v = info.extra.visible_rect;
    const RECT   visible = {v.x, v.y, v.x + v.width, v.y + v.height};

    if (!m_bSharedFailed)
    {
        const bool bOk = paintType == PET_POPUP ? m_Shared.OnPopupFrame(info.shared_texture_handle, visible)
                                                : m_Shared.OnFrame(info.shared_texture_handle, visible);
        if (bOk)
        {
            if (paintType == PET_VIEW)
                m_bSharedActive = true;
            return;
        }
        m_bSharedFailed = true;
        m_bSharedActive = false;
        CWebSharedFrames::Disable();
        WriteDebugEvent("CM Turbo: panele prosto z karty wylaczone, nie udalo sie otworzyc obrazu strony");
    }

    int width = 0, height = 0;
    if (CWebSharedFrames::ReadBack(info.shared_texture_handle, visible, m_ReadBack, width, height))
    {
        g_iReadBackFrames++;
        PaintBuffer(paintType, {}, m_ReadBack.data(), width, height);
    }
}
#endif

void CWebView::PaintBuffer(CefRenderHandler::PaintElementType paintType, const CefRenderHandler::RectList& dirtyRects, const void* buffer, int width, int height)
{
    if (m_bBeingDestroyed) [[unlikely]]
        return;

    std::unique_lock lock(m_RenderData.dataMutex);

    // Copy popup buffer
    if (paintType == PET_POPUP)
    {
        // Validate buffer parameter from CEF
        if (!buffer || width <= 0 || height <= 0) [[unlikely]]
            return;

        // Allocate buffer based on actual paint dimensions, not OnPopupSize rect
        // This prevents buffer overflow when CEF provides different dimensions
        // Check for integer overflow in size calculation: width * height * CEF_PIXEL_STRIDE must fit in size_t
        constexpr auto maxDimension = INT_MAX / CEF_PIXEL_STRIDE;
        if (width > maxDimension || height > maxDimension) [[unlikely]]
            return;  // Individual dimension too large
        if (static_cast<size_t>(width) > SIZE_MAX / (static_cast<size_t>(height) * CEF_PIXEL_STRIDE)) [[unlikely]]
            return;  // width * height * stride would overflow

        const auto requiredSize = static_cast<size_t>(width) * static_cast<size_t>(height) * CEF_PIXEL_STRIDE;

        // Calculate current size safely to avoid overflow
        size_t      currentSize = 0;
        const auto& popupRect = m_RenderData.popupRect;
        if (popupRect.width > 0 && popupRect.height > 0 && popupRect.width <= maxDimension && popupRect.height <= maxDimension &&
            static_cast<size_t>(popupRect.width) <= SIZE_MAX / (static_cast<size_t>(popupRect.height) * CEF_PIXEL_STRIDE)) [[likely]]
        {
            currentSize = static_cast<size_t>(popupRect.width) * static_cast<size_t>(popupRect.height) * CEF_PIXEL_STRIDE;
        }

        // Reallocate if size changed or buffer doesn't exist
        if (!m_RenderData.popupBuffer || requiredSize != currentSize) [[unlikely]]
        {
            m_RenderData.popupBuffer = std::make_unique<byte[]>(requiredSize);
            // Update rect to reflect actual dimensions
            m_RenderData.popupRect.width = width;
            m_RenderData.popupRect.height = height;
        }

        std::memcpy(m_RenderData.popupBuffer.get(), buffer, requiredSize);

        // Popup path doesn't wait, so no need to signal
        return;
    }

    if (!buffer || width <= 0 || height <= 0) [[unlikely]]
        return;

    constexpr auto maxDimension = INT_MAX / CEF_PIXEL_STRIDE;
    if (width > maxDimension || height > maxDimension) [[unlikely]]
        return;
    if (static_cast<size_t>(width) > SIZE_MAX / (static_cast<size_t>(height) * CEF_PIXEL_STRIDE)) [[unlikely]]
        return;

    const size_t requiredSize = static_cast<size_t>(width) * static_cast<size_t>(height) * CEF_PIXEL_STRIDE;
    const bool   bSizeChanged = !m_RenderData.buffer || m_RenderData.bufferSize != requiredSize || m_RenderData.width != width || m_RenderData.height != height;

    if (bSizeChanged)
    {
        m_RenderData.buffer = std::make_unique<byte[]>(requiredSize);
        m_RenderData.bufferSize = requiredSize;
    }

    const auto* const source = static_cast<const byte*>(buffer);
    auto* const       dest = m_RenderData.buffer.get();

    if (bSizeChanged || dirtyRects.empty())
    {
        std::memcpy(dest, source, requiredSize);
        m_RenderData.fullDirty = true;
    }
    else
    {
        const size_t pitch = static_cast<size_t>(width) * CEF_PIXEL_STRIDE;
        for (const CefRect& r : dirtyRects)
        {
            const int x0 = std::max(0, r.x), y0 = std::max(0, r.y);
            const int x1 = std::min(width, r.x + r.width), y1 = std::min(height, r.y + r.height);
            if (x1 <= x0 || y1 <= y0)
                continue;

            if (x0 == 0 && x1 == width)
            {
                const size_t offset = static_cast<size_t>(y0) * pitch;
                std::memcpy(dest + offset, source + offset, static_cast<size_t>(y1 - y0) * pitch);
            }
            else
            {
                const size_t rowBytes = static_cast<size_t>(x1 - x0) * CEF_PIXEL_STRIDE;
                for (int y = y0; y < y1; ++y)
                {
                    const size_t offset = static_cast<size_t>(y) * pitch + static_cast<size_t>(x0) * CEF_PIXEL_STRIDE;
                    std::memcpy(dest + offset, source + offset, rowBytes);
                }
            }

            if (!m_RenderData.dirtyValid)
            {
                m_RenderData.dirty = CefRect(x0, y0, x1 - x0, y1 - y0);
                m_RenderData.dirtyValid = true;
            }
            else
            {
                const int nx0 = std::min(m_RenderData.dirty.x, x0), ny0 = std::min(m_RenderData.dirty.y, y0);
                const int nx1 = std::max(m_RenderData.dirty.x + m_RenderData.dirty.width, x1);
                const int ny1 = std::max(m_RenderData.dirty.y + m_RenderData.dirty.height, y1);
                m_RenderData.dirty = CefRect(nx0, ny0, nx1 - nx0, ny1 - ny0);
            }
        }
    }

    m_RenderData.width = width;
    m_RenderData.height = height;
    m_RenderData.changed = true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLoadHandler::OnLoadStart                    //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLoadHandler.html#OnLoadStart(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, TransitionType transitionType)
{
    // Note: TransitionType parameter is deprecated in CEF3 but still required by virtual interface override
    SString strURL = UTF16ToMbUTF8(frame->GetURL());
    if (strURL == "blank")
        return;

    // Queue event to run on the main thread
    QueueBrowserEvent("OnLoadStart",
                      [url = strURL, isMain = frame->IsMain()](CWebBrowserEventsInterface* iface) { iface->Events_OnLoadingStart(url, isMain); });
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLoadHandler::OnLoadEnd                      //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLoadHandler.html#OnLoadEnd(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,int) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode)
{
    // Set browser volume once again
    SetAudioVolume(m_fVolume);

    if (frame->IsMain())
    {
        SString strURL = UTF16ToMbUTF8(frame->GetURL());

        // Queue event to run on the main thread
        QueueBrowserEvent("OnLoadEnd", [url = strURL](CWebBrowserEventsInterface* iface) { iface->Events_OnDocumentReady(url); });
    }
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLoadHandler::OnLoadError                    //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLoadHandler.html#OnLoadError(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,ErrorCode,constCefString&,constCefString&)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefLoadHandler::ErrorCode errorCode, const CefString& errorText,
                           const CefString& failedURL)
{
    SString strURL = UTF16ToMbUTF8(frame->GetURL());

    // Queue event to run on the main thread
    QueueBrowserEvent("OnLoadError", [url = strURL, errorCode, errorDescription = SString(errorText)](CWebBrowserEventsInterface* iface) mutable
                      { iface->Events_OnLoadingFailed(url, errorCode, errorDescription); });
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRequestHandler::OnBeforeBrowe               //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRequestHandler.html#OnBeforeBrowse(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,CefRefPtr%3CCefRequest%3E,bool)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus status, int error_code, const CefString& error_string)
{
    if (!browser || m_bBeingDestroyed)
        return;
    const DWORD dwNow = static_cast<DWORD>(GetTickCount32());
    if (dwNow - m_dwCmlCrashWindow > 60000)
    {
        m_dwCmlCrashWindow = dwNow;
        m_uiCmlCrashes = 0;
    }
    if (++m_uiCmlCrashes > 3)
        return;
    browser->Reload();
}

bool CWebView::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request, bool userGesture, bool isRedirect)
{
    /*
        From documentation:
        The |request| object cannot be modified in this callback.
        CefLoadHandler::OnLoadingStateChange will be called twice in all cases. If the navigation is allowed CefLoadHandler::OnLoadStart and
       CefLoadHandler::OnLoadEnd will be called. If the navigation is canceled CefLoadHandler::OnLoadError will be called with an |errorCode| value of
       ERR_ABORTED.
    */

    CefURLParts urlParts;
    if (!CefParseURL(request->GetURL(), urlParts))
        return true;  // Cancel if invalid URL (this line will normally not be executed)

    bool    bResult;
    WString scheme = urlParts.scheme.str;
    if (scheme == L"http" || scheme == L"https")
    {
        SString host = UTF16ToMbUTF8(urlParts.host.str);
        if (host != "mta")
        {
            if (IsLocal() || g_pCore->GetWebCore()->GetDomainState(host, true) != eURLState::WEBPAGE_ALLOWED)
                bResult = true;  // Block remote here
            else
                bResult = false;  // Allow
        }
        else
            bResult = false;
    }
    else
        bResult = true;  // Block other schemes

    // Check if we're in the browser's main frame or only a frame element of the current page
    bool bIsMainFrame = frame->IsMain();

    // Queue event to run on the main thread
    QueueBrowserEvent("OnNavigate", [url = SString(request->GetURL()), blocked = bResult, isMain = bIsMainFrame](CWebBrowserEventsInterface* iface) mutable
                      { iface->Events_OnNavigate(url, blocked, isMain); });

    // Return execution to CEF
    return bResult;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefRequestHandler::OnBeforeResourceLoad        //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRequestHandler.html#OnBeforeResourceLoad(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,CefRefPtr%3CCefRequest%3E)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
CefResourceRequestHandler::ReturnValue CWebView::OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
                                                                      CefRefPtr<CefCallback> callback)
{
    // Mostly the same as CWebView::OnBeforeBrowse
    CefURLParts urlParts;
    if (!CefParseURL(request->GetURL(), urlParts))
        return RV_CANCEL;  // Cancel if invalid URL (this line will normally not be executed)

    SString domain = UTF16ToMbUTF8(urlParts.host.str);

    // Add some information to the HTTP header
    {
        CefRequest::HeaderMap headerMap;
        request->GetHeaderMap(headerMap);
        auto iter = headerMap.find("User-Agent");

        if (iter != headerMap.end())
        {
            // Add MTA:SA "watermark"
            iter->second = iter->second.ToString() + "; " MTA_CEF_USERAGENT;

            // Add 'Android' to get the mobile version
            SString strPropertyValue;
            if (GetProperty("mobile", strPropertyValue) && strPropertyValue == "1")
                iter->second = iter->second.ToString() + "; Mobile Android";

            // Allow YouTube TV to work (#1162)
            if (domain == "www.youtube.com" && UTF16ToMbUTF8(urlParts.path.str) == "/tv")
                iter->second = iter->second.ToString() + "; SMART-TV; Tizen 4.0";

            request->SetHeaderMap(headerMap);
        }

        // Fix youtube embed (#4531)
        if (domain == "www.youtube.com" && UTF16ToMbUTF8(urlParts.path.str).find("/embed") == 0)
            request->SetReferrer("https://mtasa.com/", REFERRER_POLICY_ORIGIN);
    }

    WString scheme = urlParts.scheme.str;
    if (scheme == L"http" || scheme == L"https")
    {
        if (domain != "mta")
        {
            if (IsLocal())
                return RV_CANCEL;  // Block remote requests in local mode generally

            eURLState urlState = g_pCore->GetWebCore()->GetDomainState(domain, true);
            if (urlState != eURLState::WEBPAGE_ALLOWED)
            {
                // Trigger onClientBrowserResourceBlocked event
                QueueBrowserEvent(
                    "OnResourceBlocked",
                    [url = SString(request->GetURL()), domain, reason = static_cast<unsigned char>(urlState == eURLState::WEBPAGE_NOT_LISTED ? 0 : 1)](
                        CWebBrowserEventsInterface* iface) mutable { iface->Events_OnResourceBlocked(url, domain, reason); });

                return RV_CANCEL;  // Block if explicitly forbidden
            }

            // Allow
            return RV_CONTINUE;
        }
        else
            return RV_CONTINUE;
    }
    else if (scheme == L"blob")
    {
        return RV_CONTINUE;
    }

    // Trigger onClientBrowserResourceBlocked event
    QueueBrowserEvent("OnResourceBlocked",
                      [url = SString(request->GetURL())](CWebBrowserEventsInterface* iface) mutable { iface->Events_OnResourceBlocked(url, "", 2); });

    // Block everything else
    return RV_CANCEL;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLifeSpanHandler::OnBeforeClose              //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLifeSpanHandler.html#OnBeforeClose(CefRefPtr%3CCefBrowser%3E) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnBeforeClose(CefRefPtr<CefBrowser> browser)
{
    // Remove events owned by this webview and invoke left callbacks
    if (auto pWebCore = g_pCore->GetWebCore(); pWebCore) [[likely]]
    {
        pWebCore->RemoveWebViewEvents(this);

        // Remove focused web view reference
        if (pWebCore->GetFocusedWebView() == this)
            pWebCore->SetFocusedWebView(nullptr);
    }

    SetCefBrowser(nullptr);
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLifeSpanHandler::OnBeforePopup              //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLifeSpanHandler.html#OnBeforePopup(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,constCefString&,constCefString&,constCefPopupFeatures&,CefWindowInfo&,CefRefPtr%3CCefClient%3E&,CefBrowserSettings&,bool*)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
#ifdef MTA_MAETRO
bool CWebView::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& target_url, const CefString& target_frame_name,
                             CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture, const CefPopupFeatures& popupFeatures,
                             CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client, CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                             bool* no_javascript_access)
#else
bool CWebView::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id, const CefString& target_url,
                             const CefString& target_frame_name, CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                             const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client, CefBrowserSettings& settings,
                             CefRefPtr<CefDictionaryValue>& extra_info, bool* no_javascript_access)
#endif
{
    // ATTENTION: This method is called on the IO thread

    // Trigger the popup/new tab event
    SString strTagetURL = UTF16ToMbUTF8(target_url);
    SString strOpenerURL = UTF16ToMbUTF8(frame->GetURL());

    // Queue event to run on the main thread
    QueueBrowserEvent("OnBeforePopup",
                      [target = strTagetURL, opener = strOpenerURL](CWebBrowserEventsInterface* iface) { iface->Events_OnPopup(target, opener); });

    // Block popups generally
    return true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefLifeSpanHandler::OnAfterCreated             //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefLifeSpanHandler.html#OnAfterCreated(CefRefPtr<CefBrowser>) //
//                                                                //
////////////////////////////////////////////////////////////////////
namespace
{
    class CDeferredCloseTask : public CefTask
    {
    public:
        explicit CDeferredCloseTask(CefRefPtr<CefBrowser> browser) : m_Browser(browser) {}
        void Execute() override
        {
            if (m_Browser)
                m_Browser->GetHost()->CloseBrowser(true);
        }

    private:
        CefRefPtr<CefBrowser> m_Browser;
        IMPLEMENT_REFCOUNTING(CDeferredCloseTask);
    };
}

void CWebView::OnAfterCreated(CefRefPtr<CefBrowser> browser)
{
    if (m_bBeingDestroyed)
    {
        CefPostTask(TID_UI, new CDeferredCloseTask(browser));
        return;
    }

    // Set web view reference
    SetCefBrowser(browser);

    // Call created event callback
    QueueBrowserEvent("OnAfterCreated", [](CWebBrowserEventsInterface* iface) { iface->Events_OnCreated(); });
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefJSDialogHandler::OnJSDialog                 //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefJSDialogHandler.html#OnJSDialog(CefRefPtr%3CCefBrowser%3E,constCefString&,constCefString&,JSDialogType,constCefString&,constCefString&,CefRefPtr%3CCefJSDialogCallback%3E,bool&)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
bool CWebView::OnJSDialog(CefRefPtr<CefBrowser> browser, const CefString& origin_url, CefJSDialogHandler::JSDialogType dialog_type,
                          const CefString& message_text, const CefString& default_prompt_text, CefRefPtr<CefJSDialogCallback> callback, bool& suppress_message)
{
    // TODO: Provide a way to influence Javascript dialogs via Lua
    // e.g. addEventHandler("onClientBrowserDialog", browser, function(message, defaultText) continueBrowserDialog("My input") end)

    // Suppress the dialog
    suppress_message = true;
    return false;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefDialogHandler::OnFileDialog                 //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefDialogHandler.html#OnFileDialog(CefRefPtr%3CCefBrowser%3E,FileDialogMode,constCefString&,constCefString&,conststd::vector%3CCefString%3E&,CefRefPtr%3CCefFileDialogCallback%3E)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
#ifdef MTA_MAETRO
bool CWebView::OnFileDialog(CefRefPtr<CefBrowser> browser, CefDialogHandler::FileDialogMode mode, const CefString& title, const CefString& default_file_path,
                            const std::vector<CefString>& accept_filters, CefRefPtr<CefFileDialogCallback> callback)
#else
bool CWebView::OnFileDialog(CefRefPtr<CefBrowser> browser, FileDialogMode mode, const CefString& title, const CefString& default_file_path,
                            const std::vector<CefString>& accept_filters, const std::vector<CefString>& accept_extensions,
                            const std::vector<CefString>& accept_descriptions, CefRefPtr<CefFileDialogCallback> callback)
#endif
{
    // Don't show the dialog
    return true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefDisplayHandler::OnTitleChange               //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefDisplayHandler.html#OnTitleChange(CefRefPtr%3CCefBrowser%3E,constCefString&) //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title)
{
    m_CurrentTitle = UTF16ToMbUTF8(title);
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefDisplayHandler::OnTooltip                   //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefDisplayHandler.html#OnTooltip(CefRefPtr%3CCefBrowser%3E,CefString&) //
//                                                                //
////////////////////////////////////////////////////////////////////
bool CWebView::OnTooltip(CefRefPtr<CefBrowser> browser, CefString& title)
{
    // Queue event to run on the main thread
    QueueBrowserEvent("OnTooltip", [tooltip = UTF16ToMbUTF8(title)](CWebBrowserEventsInterface* iface) mutable { iface->Events_OnTooltip(tooltip); });

    return true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefDisplayHandler::OnConsoleMessage            //
// https://magpcss.org/ceforum/apidocs/projects/%28default%29/CefDisplayHandler.html#OnConsoleMessage%28CefRefPtr%3CCefBrowser%3E,constCefString&,constCefString&,int%29
// //
//                                                                //
////////////////////////////////////////////////////////////////////
bool CWebView::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message, const CefString& source, int line)
{
    // Note: cef_log_severity_t parameter is deprecated in CEF3 but required for virtual override
    // Redirect console message to debug window (if development mode is enabled)
    if (g_pCore->GetWebCore()->IsTestModeEnabled())
    {
        g_pCore->GetWebCore()->AddEventToEventQueue(
            [message, source]()
            { g_pCore->DebugPrintfColor("[BROWSER] Console: %s (%s)", 255, 0, 0, UTF16ToMbUTF8(message).c_str(), UTF16ToMbUTF8(source).c_str()); }, this,
            "OnConsoleMessage");
    }

    return true;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefDisplayHandler::OnCursorChange              //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefRenderHandler.html#OnCursorChange(CefRefPtr%3CCefBrowser%3E,CefCursorHandle) //
//                                                                //
////////////////////////////////////////////////////////////////////
bool CWebView::OnCursorChange(CefRefPtr<CefBrowser> browser, CefCursorHandle cursor, cef_cursor_type_t type, const CefCursorInfo& cursorInfo)
{
    // Find the cursor index by the cursor handle
    unsigned char cursorIndex = static_cast<unsigned char>(type);

    // Queue event to run on the main thread
    QueueBrowserEvent("OnCursorChange", [cursorIndex](CWebBrowserEventsInterface* iface) { iface->Events_OnChangeCursor(cursorIndex); });

    return false;
}

////////////////////////////////////////////////////////////////////
//                                                                //
// Implementation: CefContextMenuHandler::OnBeforeContextMenu     //
// https://magpcss.org/ceforum/apidocs3/projects/(default)/CefContextMenuHandler.html#OnBeforeContextMenu(CefRefPtr%3CCefBrowser%3E,CefRefPtr%3CCefFrame%3E,CefRefPtr%3CCefContextMenuParams%3E,CefRefPtr%3CCefMenuModel%3E)
// //
//                                                                //
////////////////////////////////////////////////////////////////////
void CWebView::OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params,
                                   CefRefPtr<CefMenuModel> model)
{
    // Show no context menu
    model->Clear();
}

void CWebView::ResumeCefThread()
{
    {
        // It's recommended to unlock a mutex before the cv notifying to avoid a possible pessimization
        std::unique_lock<std::mutex> lock(m_RenderData.dataMutex);
        m_RenderData.cefThreadState = ECefThreadState::Running;
    }

    m_RenderData.cefThreadCv.notify_all();
}
