/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CProxyDirectInputDevice8.cpp
 *  PURPOSE:     DirectInput 8 device function hooking proxy
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include <game/CCamera.h>
#include <game/CCam.h>

CProxyDirectInputDevice8::CProxyDirectInputDevice8(IDirectInputDevice8A* pDevice)
{
    WriteDebugEvent(SString("CProxyDirectInputDevice8::CProxyDirectInputDevice8 %08x", this));
    CCore::GetSingleton().ApplyHooks2();

    // Initialize our device member variable.
    m_pDevice = pDevice;
    m_bDropDataIfInputGoesToGUI = true;

    // Don't block joystick if GUI wants input (so same as XInput joystick)
    DIDEVICEINSTANCE didi;
    didi.dwSize = sizeof didi;
    HRESULT hResult = GetDeviceInfo(&didi);
    if (SUCCEEDED(hResult))
    {
        uint uiType = didi.dwDevType & 0xff;
        uint uiSubType = (didi.dwDevType >> 8) & 0xff;
        uint uiHid = (didi.dwDevType >> 16) & 0xff;

        if (uiType == DI8DEVTYPE_GAMEPAD || uiType == DI8DEVTYPE_JOYSTICK)
            m_bDropDataIfInputGoesToGUI = false;

        WriteDebugEvent(SString("   CProxyDirectInputDevice8 Device:%08x  Type:0x%x  SubType:0x%x  HID:0x%x  ProductName:%s", pDevice, uiType, uiSubType, uiHid,
                                didi.tszProductName));
    }
    else
        WriteDebugEvent(SString("   CProxyDirectInputDevice8 GetDeviceInfo failed:%08x", hResult));
}

CProxyDirectInputDevice8::~CProxyDirectInputDevice8()
{
    GetJoystickManager()->RemoveDevice(m_pDevice);
    WriteDebugEvent(SString("CProxyDirectInputDevice8::~CProxyDirectInputDevice8 %08x", this));
}

/*** IUnknown methods ***/
HRESULT CProxyDirectInputDevice8::QueryInterface(REFIID riid, LPVOID* ppvObj)
{
    return m_pDevice->QueryInterface(riid, ppvObj);
}

ULONG CProxyDirectInputDevice8::AddRef()
{
    return m_pDevice->AddRef();
}

ULONG CProxyDirectInputDevice8::Release()
{
    // Call original function
    ULONG ulRefCount = m_pDevice->Release();
    if (ulRefCount == 0)
    {
        WriteDebugEvent("Releasing IDirectInputDevice8 Proxy...");
        delete this;
    }
    return ulRefCount;
}

/*** IDirectInputDevice8A methods ***/
HRESULT CProxyDirectInputDevice8::GetCapabilities(LPDIDEVCAPS a)
{
    return m_pDevice->GetCapabilities(a);
}

HRESULT CProxyDirectInputDevice8::EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA a, LPVOID b, DWORD c)
{
    return m_pDevice->EnumObjects(a, b, c);
}

HRESULT CProxyDirectInputDevice8::GetProperty(REFGUID a, LPDIPROPHEADER b)
{
    return m_pDevice->GetProperty(a, b);
}

HRESULT CProxyDirectInputDevice8::SetProperty(REFGUID a, LPCDIPROPHEADER b)
{
    return m_pDevice->SetProperty(a, b);
}

HRESULT CProxyDirectInputDevice8::Acquire()
{
    return m_pDevice->Acquire();
}

HRESULT CProxyDirectInputDevice8::Unacquire()
{
    return m_pDevice->Unacquire();
}

namespace
{
    float g_fCmlMouseRestX = 0.0f;
    float g_fCmlMouseRestY = 0.0f;

    void CmlScaleMouse(DIMOUSESTATE* pState)
    {
        CGame* pGame = CCore::GetSingleton().GetGame();
        if (!pGame || !CCore::GetSingleton().IsConnected())
            return;
        CCamera* pCamera = pGame->GetCamera();
        CCam*    pCam = pCamera ? pCamera->GetCam(pCamera->GetActiveCam()) : nullptr;
        if (!pCam)
            return;
        const char* szCvar = nullptr;
        switch (pCam->GetMode())
        {
            case MODE_CAM_ON_A_STRING:
            case MODE_BEHINDBOAT:
                szCvar = "cml_mouse_veh";
                break;
            case MODE_SNIPER:
            case MODE_ROCKETLAUNCHER:
            case MODE_M16_1STPERSON:
            case MODE_HELICANNON_1STPERSON:
            case MODE_CAMERA:
            case MODE_ROCKETLAUNCHER_HS:
            case MODE_AIMWEAPON:
            case MODE_AIMWEAPON_FROMCAR:
            case MODE_AIMWEAPON_ATTACHED:
                szCvar = "cml_mouse_aim";
                break;
            default:
                return;
        }
        const int iPercent = std::max(10, std::min(CVARS_GET_VALUE<int>(szCvar), 300));
        if (iPercent == 100)
            return;
        const float fScale = iPercent / 100.0f;
        const float fX = pState->lX * fScale + g_fCmlMouseRestX;
        const float fY = pState->lY * fScale + g_fCmlMouseRestY;
        pState->lX = static_cast<LONG>(fX);
        pState->lY = static_cast<LONG>(fY);
        g_fCmlMouseRestX = fX - pState->lX;
        g_fCmlMouseRestY = fY - pState->lY;
    }
}

HRESULT CProxyDirectInputDevice8::GetDeviceState(DWORD a, LPVOID b)
{
    HRESULT hResult = 0;
    DWORD   dwNumItems = INFINITE;

    // If the GUI has focus, we don't let the game grab any input
    if (m_bDropDataIfInputGoesToGUI && CLocalGUI::GetSingletonPtr())
    {
        if (CLocalGUI::GetSingleton().InputGoesToGUI())
        {
            // Need to call GetDeviceState here to drain the input buffer.
            // Otherwise, once we let go of our hook, the game will get all the
            // movements on the device.
            hResult = m_pDevice->GetDeviceState(a, b);

            // Clear the buffer so the game won't get any events.
            memset(b, 0, a);

            m_pDevice->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), NULL, &dwNumItems, 0);

            return hResult;
        }
    }

    hResult = m_pDevice->GetDeviceState(a, b);
    if (SUCCEEDED(hResult) && b && (a == sizeof(DIMOUSESTATE) || a == sizeof(DIMOUSESTATE2)))
        CmlScaleMouse(static_cast<DIMOUSESTATE*>(b));
    return hResult;
}

HRESULT CProxyDirectInputDevice8::GetDeviceData(DWORD a, LPDIDEVICEOBJECTDATA b, LPDWORD c, DWORD d)
{
    HRESULT hResult = 0;
    DWORD   dwNumItems = INFINITE;
    // If the GUI has focus, we don't let the game grab any input
    if (m_bDropDataIfInputGoesToGUI && CLocalGUI::GetSingletonPtr())
    {
        if (CLocalGUI::GetSingleton().InputGoesToGUI())
        {
            // Record result.
            hResult = m_pDevice->GetDeviceData(a, b, c, d);

            // Flush data buffer.
            if (d != DIGDD_PEEK)
            {
                m_pDevice->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), NULL, &dwNumItems, 0);
            }

            // Clear strucutre(s).
            memset(b, 0, a * (*c));
            return hResult;
        }
    }

    return m_pDevice->GetDeviceData(a, b, c, d);
}

HRESULT CProxyDirectInputDevice8::SetDataFormat(LPCDIDATAFORMAT a)
{
    GetJoystickManager()->OnSetDataFormat(m_pDevice, a);
    return m_pDevice->SetDataFormat(a);
}

HRESULT CProxyDirectInputDevice8::SetEventNotification(HANDLE a)
{
    return m_pDevice->SetEventNotification(a);
}

HRESULT CProxyDirectInputDevice8::SetCooperativeLevel(HWND a, DWORD b)
{
    HRESULT hResult;

    hResult = m_pDevice->SetCooperativeLevel(a, b /*&(~DISCL_EXCLUSIVE|DISCL_NONEXCLUSIVE)*/);

    return hResult;
}

HRESULT CProxyDirectInputDevice8::GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA a, DWORD b, DWORD c)
{
    return m_pDevice->GetObjectInfo(a, b, c);
}

HRESULT CProxyDirectInputDevice8::GetDeviceInfo(LPDIDEVICEINSTANCEA a)
{
    return m_pDevice->GetDeviceInfo(a);
}

HRESULT CProxyDirectInputDevice8::RunControlPanel(HWND a, DWORD b)
{
    return m_pDevice->RunControlPanel(a, b);
}

HRESULT CProxyDirectInputDevice8::Initialize(HINSTANCE a, DWORD b, REFGUID c)
{
    return m_pDevice->Initialize(a, b, c);
}

HRESULT CProxyDirectInputDevice8::CreateEffect(REFGUID a, LPCDIEFFECT b, LPDIRECTINPUTEFFECT* c, LPUNKNOWN d)
{
    return m_pDevice->CreateEffect(a, b, c, d);
}

HRESULT CProxyDirectInputDevice8::EnumEffects(LPDIENUMEFFECTSCALLBACKA a, LPVOID b, DWORD c)
{
    return m_pDevice->EnumEffects(a, b, c);
}

HRESULT CProxyDirectInputDevice8::GetEffectInfo(LPDIEFFECTINFOA a, REFGUID b)
{
    return m_pDevice->GetEffectInfo(a, b);
}

HRESULT CProxyDirectInputDevice8::GetForceFeedbackState(LPDWORD a)
{
    return m_pDevice->GetForceFeedbackState(a);
}

HRESULT CProxyDirectInputDevice8::SendForceFeedbackCommand(DWORD a)
{
    return m_pDevice->SendForceFeedbackCommand(a);
}

HRESULT CProxyDirectInputDevice8::EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK a, LPVOID b, DWORD c)
{
    return m_pDevice->EnumCreatedEffectObjects(a, b, c);
}

HRESULT CProxyDirectInputDevice8::Escape(LPDIEFFESCAPE a)
{
    return m_pDevice->Escape(a);
}

HRESULT CProxyDirectInputDevice8::Poll()
{
    return m_pDevice->Poll();
}

HRESULT CProxyDirectInputDevice8::SendDeviceData(DWORD a, LPCDIDEVICEOBJECTDATA b, LPDWORD c, DWORD d)
{
    return m_pDevice->SendDeviceData(a, b, c, d);
}

HRESULT CProxyDirectInputDevice8::EnumEffectsInFile(LPCSTR a, LPDIENUMEFFECTSINFILECALLBACK b, LPVOID c, DWORD d)
{
    return m_pDevice->EnumEffectsInFile(a, b, c, d);
}

HRESULT CProxyDirectInputDevice8::WriteEffectToFile(LPCSTR a, DWORD b, LPDIFILEEFFECT c, DWORD d)
{
    return m_pDevice->WriteEffectToFile(a, b, c, d);
}

HRESULT CProxyDirectInputDevice8::BuildActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c)
{
    return m_pDevice->BuildActionMap(a, b, c);
}

HRESULT CProxyDirectInputDevice8::SetActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c)
{
    return m_pDevice->SetActionMap(a, b, c);
}

HRESULT CProxyDirectInputDevice8::GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA a)
{
    return m_pDevice->GetImageInfo(a);
}
