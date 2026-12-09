#include "StdInc.h"
#include "CCmlSettings.h"
#include <game/CGame.h>
#include <game/CSettings.h>
#include <core/CClientCommands.h>
#include "CSteamClient.h"
#include "DXHook/CProxyDirect3DDevice9.h"
#include "DXHook/CProxyDirect3D9.h"
#include "DXHook/CWorldUpscale.h"
#include "DXHook/CWorldLook.h"

bool          CCmlSettings::ms_bDirty = false;
bool          CCmlSettings::ms_bRestart = false;
unsigned long CCmlSettings::ms_ulSaveAt = 0;

namespace
{
    struct SCmlAddon
    {
        const char* szId;
        const char* szFile;
        const char* szSha256;
    };

    const SCmlAddon g_CmlAddons[] = {
        {"silentpatch", "SilentPatchSA.asi", "908e1d12e36ba809a8ce584be0bd29239349968259a5de593f9b0cc71dbb352b"},
        {"p2dfx", "SALodLights.asi", "1426a4330a80f965dd741f70e44cd277831c8b8f7a95ba3a8bf301519c3f25dc"},
        {"dxvk", "d3d9.dll", "87bf64722eb56867e16fa420683f73a7fe337c960f61d5e14161912e6063eb5b"},
    };

    SString CmlAddonsDir() { return CalcMTASAPath(PathJoin("mta", "addons")); }

    bool CmlAddonFileOk(const char* szId, const SString& strPath)
    {
        for (const auto& a : g_CmlAddons)
            if (strcmp(a.szId, szId) == 0)
                return GenerateSha256HexStringFromFile(strPath).CompareI(a.szSha256);
        return false;
    }

    std::set<SString> CmlAddonsRead()
    {
        std::set<SString> out;
        SString           strText;
        const SString     strFile = PathJoin(CmlAddonsDir(), "enabled.txt");
        if (!FileExists(strFile))
        {
            for (const auto& a : g_CmlAddons)
                if (strcmp(a.szId, "p2dfx") != 0 && strcmp(a.szId, "silentpatch") != 0 && FileExists(PathJoin(CmlAddonsDir(), a.szId, a.szFile)))
                    out.insert(a.szId);
            return out;
        }
        FileLoad(strFile, strText, 4096);
        std::vector<SString> parts;
        strText.Replace("\r", "").Split("\n", parts);
        for (const SString& p : parts)
            for (const auto& a : g_CmlAddons)
                if (p == a.szId)
                    out.insert(p);
        return out;
    }

    void CmlAddonsWrite(const std::set<SString>& ids)
    {
        SString strText;
        for (const auto& a : g_CmlAddons)
            if (ids.count(a.szId))
                strText += SString("%s\n", a.szId);
        MakeSureDirExists(PathJoin(CmlAddonsDir(), "enabled.txt"));
        FileSave(PathJoin(CmlAddonsDir(), "enabled.txt"), strText);
    }

}

void CCmlSettings::LoadAddons()
{
    const SString strBoot = PathJoin(CmlAddonsDir(), "boot.flag");
    const SString strDefaults = PathJoin(CmlAddonsDir(), "defaults.flag");
    std::set<SString> ids = CmlAddonsRead();
    if (!FileExists(strDefaults))
    {
        if (FileExists(strBoot))
            FileDelete(strBoot);
        MakeSureDirExists(strDefaults);
        FileSave(strDefaults, "1");
    }
    {
        const SString strDxvkOff = PathJoin(CmlAddonsDir(), "dxvk_off.flag");
        const SString strDxvkDefault = PathJoin(CmlAddonsDir(), "dxvk_default.flag");
        const bool    bWasTurnedOff = FileExists(strDxvkOff);
        if (bWasTurnedOff || !FileExists(strDxvkDefault))
        {
            if (FileExists(PathJoin(CmlAddonsDir(), "dxvk", "d3d9.dll")) && FileExists(PathJoin(CmlAddonsDir(), "enabled.txt")) && ids.insert("dxvk").second)
                CmlAddonsWrite(ids);
            MakeSureDirExists(strDxvkDefault);
            FileSave(strDxvkDefault, "1");
            if (bWasTurnedOff)
                FileDelete(strDxvkOff);
        }
    }
    {
        const SString strP2dfxOff = PathJoin(CmlAddonsDir(), "p2dfx_off.flag");
        if (!FileExists(strP2dfxOff))
        {
            if (ids.erase("p2dfx"))
                CmlAddonsWrite(ids);
            MakeSureDirExists(strP2dfxOff);
            FileSave(strP2dfxOff, "1");
        }
    }
    {
        const SString strSilentOff = PathJoin(CmlAddonsDir(), "silentpatch_off.flag");
        if (!FileExists(strSilentOff))
        {
            if (ids.erase("silentpatch"))
                CmlAddonsWrite(ids);
            MakeSureDirExists(strSilentOff);
            FileSave(strSilentOff, "1");
        }
    }
    if (ids.empty())
        return;
    int iFails = 0;
    if (FileExists(strBoot))
    {
        SString strCount;
        FileLoad(strBoot, strCount, 16);
        iFails = std::max(1, atoi(strCount));
    }
    if (iFails >= 3)
    {
        FileDelete(strBoot);
        CmlAddonsWrite({});
        WriteDebugEvent("CM Turbo: trzy starty z dodatkami nie doszly do menu, dodatki wylaczone");
        return;
    }
    FileSave(strBoot, SString("%d", iFails + 1));
    for (const auto& a : g_CmlAddons)
    {
        if (!ids.count(a.szId) || strcmp(a.szId, "dxvk") == 0)
            continue;
        const SString strPath = PathJoin(CmlAddonsDir(), a.szId, a.szFile);
        if (!FileExists(strPath))
        {
            WriteDebugEvent(SString("CM Turbo: brak pliku dodatku %s", a.szId));
            continue;
        }
        if (!CmlAddonFileOk(a.szId, strPath))
        {
            WriteDebugEvent(SString("CM Turbo: plik dodatku %s jest zmieniony, nie wczytuje go", a.szId));
            continue;
        }
        HMODULE hModule = LoadLibraryExW(FromUTF8(strPath), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        WriteDebugEvent(SString("CM Turbo: dodatek %s %s", a.szId, hModule ? "wczytany" : "nie wczytal sie"));
    }
}

namespace
{
    using CmlVkVoidFn = void(__stdcall*)();
    using CmlVkGetInstanceProcAddr = CmlVkVoidFn(__stdcall*)(void*, const char*);
    using CmlVkEnumerateInstanceVersion = int(__stdcall*)(uint32_t*);
    using CmlVkCreateInstance = int(__stdcall*)(const void*, const void*, void**);
    using CmlVkDestroyInstance = void(__stdcall*)(void*, const void*);
    using CmlVkEnumeratePhysicalDevices = int(__stdcall*)(void*, uint32_t*, void**);
    using CmlVkGetPhysicalDeviceProperties = void(__stdcall*)(void*, void*);

    struct SCmlVkApplicationInfo
    {
        int         sType;
        const void* pNext;
        const char* pApplicationName;
        uint32_t    applicationVersion;
        const char* pEngineName;
        uint32_t    engineVersion;
        uint32_t    apiVersion;
    };

    struct SCmlVkInstanceCreateInfo
    {
        int                          sType;
        const void*                  pNext;
        uint32_t                     flags;
        const SCmlVkApplicationInfo* pApplicationInfo;
        uint32_t                     enabledLayerCount;
        const char* const*           ppEnabledLayerNames;
        uint32_t                     enabledExtensionCount;
        const char* const*           ppEnabledExtensionNames;
    };

    bool CmlVulkanSupports(uint32_t uiRequired, SString& strInfo, bool& bAmd)
    {
        bAmd = false;
        HMODULE hVulkan = LoadLibraryExW(L"vulkan-1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!hVulkan)
        {
            strInfo = "brak vulkan-1.dll";
            return false;
        }
        auto getProc = reinterpret_cast<CmlVkGetInstanceProcAddr>(GetProcAddress(hVulkan, "vkGetInstanceProcAddr"));
        if (!getProc)
        {
            strInfo = "brak vkGetInstanceProcAddr";
            return false;
        }
        auto     enumVersion = reinterpret_cast<CmlVkEnumerateInstanceVersion>(getProc(nullptr, "vkEnumerateInstanceVersion"));
        uint32_t uiInstance = 0x400000;
        if (enumVersion)
            enumVersion(&uiInstance);
        if (uiInstance < uiRequired)
        {
            strInfo = SString("instancja Vulkan %u.%u", uiInstance >> 22, (uiInstance >> 12) & 0x3FF);
            return false;
        }
        auto createInstance = reinterpret_cast<CmlVkCreateInstance>(getProc(nullptr, "vkCreateInstance"));
        if (!createInstance)
            return false;
        SCmlVkApplicationInfo    app = {0, nullptr, "CM Turbo", 1, "CM Turbo", 1, uiRequired};
        SCmlVkInstanceCreateInfo ci = {1, nullptr, 0, &app, 0, nullptr, 0, nullptr};
        void*                    instance = nullptr;
        if (createInstance(&ci, nullptr, &instance) != 0 || !instance)
        {
            strInfo = "vkCreateInstance nieudane";
            return false;
        }
        auto destroyInstance = reinterpret_cast<CmlVkDestroyInstance>(getProc(instance, "vkDestroyInstance"));
        auto enumDevices = reinterpret_cast<CmlVkEnumeratePhysicalDevices>(getProc(instance, "vkEnumeratePhysicalDevices"));
        auto getProps = reinterpret_cast<CmlVkGetPhysicalDeviceProperties>(getProc(instance, "vkGetPhysicalDeviceProperties"));
        bool bOk = false;
        int  iAmd[2] = {0, 0}, iOther[2] = {0, 0};
        if (enumDevices && getProps)
        {
            uint32_t uiCount = 0;
            enumDevices(instance, &uiCount, nullptr);
            std::vector<void*> devices(std::min<uint32_t>(uiCount, 16));
            uiCount = static_cast<uint32_t>(devices.size());
            if (uiCount && enumDevices(instance, &uiCount, devices.data()) >= 0)
            {
                for (uint32_t i = 0; i < uiCount; i++)
                {
                    alignas(8) unsigned char props[4096] = {};
                    getProps(devices[i], props);
                    const uint32_t uiApi = *reinterpret_cast<uint32_t*>(props);
                    const uint32_t uiType = *reinterpret_cast<uint32_t*>(props + 16);
                    const char*    szName = reinterpret_cast<const char*>(props + 20);
                    strInfo += SString("%s%s Vulkan %u.%u", strInfo.empty() ? "" : ", ", szName, uiApi >> 22, (uiApi >> 12) & 0x3FF);
                    if (uiType != 4 && uiApi >= uiRequired)
                    {
                        bOk = true;
                        const bool bDiscrete = uiType == 2;
                        const bool bIsAmd = *reinterpret_cast<uint32_t*>(props + 8) == 0x1002;
                        (bIsAmd ? iAmd : iOther)[bDiscrete ? 1 : 0]++;
                    }
                }
            }
        }
        if (iAmd[1] || iOther[1])
            bAmd = iAmd[1] && !iOther[1];
        else
            bAmd = iAmd[0] && !iOther[0];
        if (destroyInstance)
            destroyInstance(instance, nullptr);
        return bOk;
    }
}

void* CCmlSettings::DxvkCreate9Proc()
{
    static bool  bTried = false;
    static void* pProc = nullptr;
    if (bTried)
        return pProc;
    bTried = true;
    std::set<SString> ids = CmlAddonsRead();
    if (!ids.count("dxvk"))
        return nullptr;
    const SString strDir = PathJoin(CmlAddonsDir(), "dxvk");
    const SString strBoot = PathJoin(CmlAddonsDir(), "dxvk_boot.flag");
    int           iDxvkFails = 0;
    if (FileExists(strBoot))
    {
        SString strCount;
        FileLoad(strBoot, strCount, 16);
        iDxvkFails = std::max(1, atoi(strCount));
    }
    if (iDxvkFails >= 2)
    {
        FileDelete(strBoot);
        ids.erase("dxvk");
        CmlAddonsWrite(ids);
        WriteDebugEvent("CM Turbo: dwa starty z DXVK nie doszly do menu, DXVK wylaczony");
        return nullptr;
    }
    const SString strDll = PathJoin(strDir, "d3d9.dll");
    if (!FileExists(strDll))
        return nullptr;
    SString strMin;
    FileLoad(PathJoin(strDir, "vulkan_min.txt"), strMin, 16);
    uint32_t uiMajor = 1, uiMinor = 3;
    sscanf(strMin.c_str(), "%u.%u", &uiMajor, &uiMinor);
    SString strInfo;
    bool    bAmd = false;
    if (!CmlVulkanSupports((uiMajor << 22) | (uiMinor << 12), strInfo, bAmd))
    {
        WriteDebugEvent(SString("CM Turbo: DXVK pominiety, karta nie ma Vulkan %u.%u (%s)", uiMajor, uiMinor, *strInfo));
        return nullptr;
    }
    const SString strAmdFlag = PathJoin(CmlAddonsDir(), "dxvk_amd.flag");
    if (bAmd && !FileExists(strAmdFlag))
    {
        ids.erase("dxvk");
        CmlAddonsWrite(ids);
        FileSave(strAmdFlag, "1");
        WriteDebugEvent(SString("CM Turbo: DXVK domyslnie wylaczony na karcie AMD (%s)", *strInfo));
        return nullptr;
    }
    SetEnvironmentVariableW(L"DXVK_CONFIG_FILE", FromUTF8(PathJoin(strDir, "dxvk.conf")));
    SetEnvironmentVariableW(L"DXVK_LOG_PATH", FromUTF8(CalcMTASAPath(PathJoin("mta", "logs"))));
    SetEnvironmentVariableW(L"DXVK_STATE_CACHE_PATH", FromUTF8(CalcMTASAPath(PathJoin("mta", "logs"))));
    if (!GetEnvironmentVariableW(L"DXVK_LOG_LEVEL", nullptr, 0))
        SetEnvironmentVariableW(L"DXVK_LOG_LEVEL", L"warn");
    MakeSureDirExists(strBoot);
    FileSave(strBoot, SString("%d", iDxvkFails + 1));
    if (!CmlAddonFileOk("dxvk", strDll))
    {
        WriteDebugEvent("CM Turbo: plik DXVK jest zmieniony, nie wczytuje go");
        return nullptr;
    }
    HMODULE hDxvk = LoadLibraryExW(FromUTF8(strDll), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    pProc = hDxvk ? reinterpret_cast<void*>(GetProcAddress(hDxvk, "Direct3DCreate9")) : nullptr;
    WriteDebugEvent(SString("CM Turbo: DXVK %s (%s)", pProc ? "wlaczony" : "nie wczytal sie", *strInfo));
    return pProc;
}

void CCmlSettings::AddonsBooted()
{
    const SString strBoot = PathJoin(CmlAddonsDir(), "boot.flag");
    if (FileExists(strBoot))
        FileDelete(strBoot);
    const SString strDxvkBoot = PathJoin(CmlAddonsDir(), "dxvk_boot.flag");
    if (FileExists(strDxvkBoot))
        FileDelete(strDxvkBoot);
}

namespace
{
    struct SCmlPowerThrottling
    {
        ULONG Version;
        ULONG ControlMask;
        ULONG StateMask;
    };

    struct SCmlCpuSet
    {
        DWORD   Size;
        DWORD   Type;
        DWORD   Id;
        WORD    Group;
        BYTE    LogicalProcessorIndex;
        BYTE    CoreIndex;
        BYTE    LastLevelCacheIndex;
        BYTE    NumaNodeIndex;
        BYTE    EfficiencyClass;
        BYTE    AllFlags;
        DWORD   Reserved;
        DWORD64 AllocationTag;
    };

    typedef BOOL(WINAPI* PFN_CmlSetProcessInformation)(HANDLE, int, LPVOID, DWORD);
    typedef BOOL(WINAPI* PFN_CmlGetSystemCpuSetInformation)(void*, ULONG, PULONG, HANDLE, ULONG);
    typedef BOOL(WINAPI* PFN_CmlSetThreadSelectedCpuSets)(HANDLE, const ULONG*, ULONG);

    bool  g_bCmlTimerPeriod = false;
    DWORD g_dwCmlMainThreadId = 0;

    unsigned int CmlSelectPerformanceCores(bool bEnable)
    {
        HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
        auto    pfnGet = reinterpret_cast<PFN_CmlGetSystemCpuSetInformation>(GetProcAddress(hKernel, "GetSystemCpuSetInformation"));
        auto    pfnSet = reinterpret_cast<PFN_CmlSetThreadSelectedCpuSets>(GetProcAddress(hKernel, "SetThreadSelectedCpuSets"));
        if (!pfnGet || !pfnSet)
            return 0;
        if (!bEnable)
        {
            pfnSet(GetCurrentThread(), nullptr, 0);
            return 0;
        }

        ULONG ulSize = 0;
        pfnGet(nullptr, 0, &ulSize, GetCurrentProcess(), 0);
        if (ulSize == 0 || ulSize > 1024 * 1024)
            return 0;
        std::vector<BYTE> buffer(ulSize);
        if (!pfnGet(buffer.data(), ulSize, &ulSize, GetCurrentProcess(), 0))
            return 0;

        DWORD_PTR processMask = 0, systemMask = 0;
        GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask);

        std::vector<const SCmlCpuSet*> sets;
        BYTE                           minClass = 255, maxClass = 0;
        for (ULONG offset = 0; offset + sizeof(DWORD) * 2 <= ulSize;)
        {
            const SCmlCpuSet* pSet = reinterpret_cast<const SCmlCpuSet*>(buffer.data() + offset);
            if (pSet->Size == 0)
                break;
            if (pSet->Type == 0 && pSet->Size >= sizeof(SCmlCpuSet) && pSet->Group == 0)
            {
                sets.push_back(pSet);
                minClass = std::min(minClass, pSet->EfficiencyClass);
                maxClass = std::max(maxClass, pSet->EfficiencyClass);
            }
            offset += pSet->Size;
        }
        if (sets.empty() || minClass == maxClass)
        {
            pfnSet(GetCurrentThread(), nullptr, 0);
            return 0;
        }

        std::vector<ULONG> ids;
        for (const SCmlCpuSet* pSet : sets)
        {
            if (pSet->EfficiencyClass != maxClass)
                continue;
            if (pSet->LogicalProcessorIndex < sizeof(DWORD_PTR) * 8 && processMask && !(processMask & (static_cast<DWORD_PTR>(1) << pSet->LogicalProcessorIndex)))
                continue;
            ids.push_back(pSet->Id);
        }
        if (ids.empty() || !pfnSet(GetCurrentThread(), ids.data(), static_cast<ULONG>(ids.size())))
            return 0;
        return static_cast<unsigned int>(ids.size());
    }
}

void CCmlSettings::ApplyPerfSched()
{
    if (g_dwCmlMainThreadId == 0)
        g_dwCmlMainThreadId = GetCurrentThreadId();
    if (GetCurrentThreadId() != g_dwCmlMainThreadId)
        return;

    const bool bEnable = CVARS_GET_VALUE<bool>("cml_perf_sched");

    SCmlPowerThrottling throttling = {1, bEnable ? 0x1u | 0x4u : 0u, 0};
    auto pfnSetInfo = reinterpret_cast<PFN_CmlSetProcessInformation>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation"));
    const bool bThrottle = pfnSetInfo && pfnSetInfo(GetCurrentProcess(), 4, &throttling, sizeof(throttling));

    if (bEnable && !g_bCmlTimerPeriod)
        g_bCmlTimerPeriod = timeBeginPeriod(1) == TIMERR_NOERROR;
    else if (!bEnable && g_bCmlTimerPeriod)
    {
        timeEndPeriod(1);
        g_bCmlTimerPeriod = false;
    }

    SetThreadExecutionState(bEnable ? (ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED) : ES_CONTINUOUS);

    const unsigned int uiCores = CmlSelectPerformanceCores(bEnable);
    WriteDebugEvent(SString("CM Turbo: priorytet gry %s (EcoQoS %s, zegar %s, rdzenie P %u)", bEnable ? "wlaczony" : "wylaczony",
                            bThrottle ? "ok" : "brak", g_bCmlTimerPeriod ? "1 ms" : "domyslny", uiCores));
}

namespace
{
    struct SBoolCvar
    {
        const char* szKey;
        const char* szCvar;
    };

    const SBoolCvar g_BoolCvars[] = {
        {"screen_upload", "allow_screen_upload"},
        {"ext_sounds", "allow_external_sounds"},
        {"mute_master", "mute_master_when_minimized"},
        {"mute_radio", "mute_radio_when_minimized"},
        {"mute_sfx", "mute_sfx_when_minimized"},
        {"mute_mta", "mute_mta_when_minimized"},
        {"mute_voice", "mute_voice_when_minimized"},
        {"chat_fade", "chat_css_style_text"},
        {"chat_bg_hide", "chat_css_style_background"},
        {"chat_nick", "chat_nickcompletion"},
        {"chat_outline", "chat_text_outline"},
        {"flash", "server_can_flash_window"},
        {"tray", "allow_tray_notifications"},
        {"bremote", "browser_remote_websites"},
        {"bjs", "browser_remote_javascript"},
        {"pfx_win", "borderless_apply_windowed"},
        {"pfx_fs", "borderless_apply_fullscreen"},
        {"gamma_on", "borderless_gamma_enabled"},
        {"brightx_on", "borderless_brightness_enabled"},
        {"contrast_on", "borderless_contrast_enabled"},
        {"sat_on", "borderless_saturation_enabled"},
        {"look", "cml_look"},
    };

    struct SPostFx
    {
        const char* szKey;
        const char* szCvar;
    };

    const SPostFx g_PostFx[] = {
        {"gamma", "borderless_gamma_power"},
        {"brightx", "borderless_brightness_scale"},
        {"contrast", "borderless_contrast_scale"},
        {"sat", "borderless_saturation_scale"},
    };

    const char* g_ChatColors[] = {"chat_color", "chat_text_color", "chat_input_color", "chat_input_text_color"};

    CGameSettings* GS() { return CCore::GetSingleton().GetGame()->GetSettings(); }

    CControllerConfigManager* Controller() { return g_pCore->GetGame()->GetControllerConfigManager(); }

    CSettings* NativeSettings()
    {
        CMainMenu* pMenu = CLocalGUI::GetSingleton().GetMainMenu();
        return pMenu ? pMenu->GetSettingsWindow() : nullptr;
    }

    SString JStr(const SString& str)
    {
        SString out = "\"";
        for (unsigned char c : str)
        {
            if (c == '"' || c == '\\')
            {
                out += '\\';
                out += static_cast<char>(c);
            }
            else if (c < 0x20)
                out += ' ';
            else if (c == '<')
                out += "\\u003c";
            else
                out += static_cast<char>(c);
        }
        return out + "\"";
    }

    SString JNum(float f) { return SString("%.4g", f); }

    bool ParseInt(const SString& s, int iMin, int iMax, int& iOut)
    {
        if (s.empty() || s.length() > 12)
            return false;
        char* pEnd = nullptr;
        long  v = strtol(s.c_str(), &pEnd, 10);
        if (!pEnd || *pEnd || v < iMin || v > iMax)
            return false;
        iOut = static_cast<int>(v);
        return true;
    }

    bool ParseFloat(const SString& s, float fMin, float fMax, float& fOut)
    {
        if (s.empty() || s.length() > 16)
            return false;
        char* pEnd = nullptr;
        float v = strtof(s.c_str(), &pEnd);
        if (!pEnd || *pEnd || !std::isfinite(v) || v < fMin || v > fMax)
            return false;
        fOut = v;
        return true;
    }

    bool ParseBool(const SString& s, bool& bOut)
    {
        if (s == "1" || s == "true")
            bOut = true;
        else if (s == "0" || s == "false")
            bOut = false;
        else
            return false;
        return true;
    }

    bool ParseColor(const SString& s, SString& strOut, int iMinAlpha)
    {
        std::vector<SString> parts;
        s.Split(" ", parts);
        if (parts.size() != 4)
            return false;
        int v[4];
        for (int i = 0; i < 4; ++i)
            if (!ParseInt(parts[i], 0, 255, v[i]))
                return false;
        if (v[3] < iMinAlpha)
            v[3] = iMinAlpha;
        strOut = SString("%d %d %d %d", v[0], v[1], v[2], v[3]);
        return true;
    }

    void RefreshPostFx()
    {
        CScopedActiveProxyDevice scopedProxy;
        if (scopedProxy)
            scopedProxy->ApplyBorderlessPresentationTuning();
    }

    float UserRadio()
    {
        CSettings* p = NativeSettings();
        return p ? p->CmlGetRadioVolume() : GS()->GetRadioVolume() / 64.0f;
    }

    float UserSfx()
    {
        CSettings* p = NativeSettings();
        return p ? p->CmlGetSFXVolume() : GS()->GetSFXVolume() / 64.0f;
    }

    void ApplyRadio(float f)
    {
        if (CSettings* p = NativeSettings())
            p->CmlSetRadioVolume(f);
        else
            GS()->SetRadioVolume(static_cast<unsigned char>(f * CVARS_GET_VALUE<float>("mastervolume") * 64.0f));
    }

    void ApplySfx(float f)
    {
        if (CSettings* p = NativeSettings())
            p->CmlSetSFXVolume(f);
        else
            GS()->SetSFXVolume(static_cast<unsigned char>(f * CVARS_GET_VALUE<float>("mastervolume") * 64.0f));
    }

    int MaxAnisotropic()
    {
        CSettings* p = NativeSettings();
        return p ? p->CmlGetMaxAnisotropic() : 0;
    }

    int DisplayMode(bool bWindowed, int iStyle)
    {
        if (bWindowed)
            return 1;
        if (iStyle == FULLSCREEN_BORDERLESS)
            return 2;
        if (iStyle == FULLSCREEN_BORDERLESS_KEEP_RES)
            return 3;
        return 0;
    }

    int MonitorCount()
    {
        IDirect3D9* pD3D = CProxyDirect3D9::StaticGetDirect3D();
        return pD3D ? std::min(static_cast<int>(pD3D->GetAdapterCount()), 16) : 0;
    }

    SString Monitors()
    {
        IDirect3D9* pD3D = CProxyDirect3D9::StaticGetDirect3D();
        const int   iCount = MonitorCount();
        SString     out = "[";
        for (int i = 0; i < iCount; ++i)
        {
            SString        strLabel("Monitor %d", i + 1);
            MONITORINFO    mi = {sizeof(mi)};
            const HMONITOR hMon = pD3D->GetAdapterMonitor(i);
            if (hMon && GetMonitorInfoW(hMon, &mi))
            {
                strLabel += SString(", %d x %d", mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top);
                if (mi.dwFlags & MONITORINFOF_PRIMARY)
                    strLabel += ", g\xc5\x82\xc3\xb3wny";
            }
            out += SString("%s[%d,", i ? "," : "", i) + JStr(strLabel) + "]";
        }
        return out + "]";
    }

    SString VideoModes()
    {
        CGameSettings* gs = GS();
        bool           bUnsafe = CVARS_GET_VALUE<bool>("show_unsafe_resolutions");
        SString        out = "[";
        bool           bFirst = true;
        unsigned int   n = gs->GetNumVideoModes();
        for (unsigned int i = 0; i < n; ++i)
        {
            VideoMode m;
            gs->GetVideoModeInfo(&m, i);
            if (m.width < 640 || m.height < 480 || !(m.flags & rwVIDEOMODEEXCLUSIVE))
                continue;
            bool bDuplicate = false;
            for (unsigned int j = 1; j < i && !bDuplicate; ++j)
            {
                VideoMode o;
                gs->GetVideoModeInfo(&o, j);
                bDuplicate = o.width == m.width && o.height == m.height && o.depth == m.depth;
            }
            if (bDuplicate || (gs->IsUnsafeResolution(m.width, m.height) && !bUnsafe))
                continue;
            if (!bFirst)
                out += ",";
            bFirst = false;
            out += SString("[%u,%u,%u,%u]", i, m.width, m.height, m.depth);
        }
        return out + "]";
    }
}

SString CCmlSettings::Json()
{
    CGameSettings*            gs = GS();
    CControllerConfigManager* pController = Controller();

    int  iVidMode = 0, iStyle = 0;
    bool bWindowed = false, bFsMin = false;
    GetVideoModeManager()->GetNextVideoMode(iVidMode, bWindowed, bFsMin, iStyle);

    SString nick;
    CVARS_GET("nick", nick);

    SString out = "{";
    auto    add = [&out](const char* szKey, const SString& strVal) {
        if (out.length() > 1)
            out += ",";
        out += SString("\"%s\":", szKey) + strVal;
    };
    auto addB = [&add](const char* szKey, bool b) { add(szKey, b ? "true" : "false"); };
    auto addI = [&add](const char* szKey, int i) { add(szKey, SString("%d", i)); };
    auto addF = [&add](const char* szKey, float f) { add(szKey, JNum(f)); };

    add("nick", JStr(nick));
    addB("connected", g_pCore->IsConnected());
    addB("restart", ms_bRestart);
    for (const auto& b : g_BoolCvars)
        addB(b.szKey, CVARS_GET_VALUE<bool>(b.szCvar));
    for (const auto& p : g_PostFx)
        addF(p.szKey, CVARS_GET_VALUE<float>(p.szCvar));
    addB("transferbox", CVARS_GET_VALUE<bool>("always_show_transferbox"));
    addB("discord", CVARS_GET_VALUE<bool>("allow_discord_rpc"));
    addB("steam", CVARS_GET_VALUE<bool>("allow_steam_client"));
    addB("photos", CVARS_GET_VALUE<bool>("photosaving"));
    addI("mapalpha", static_cast<int>(CVARS_GET_VALUE<int>("mapalpha") * 100 / 255.0f + 0.5f));
    addI("mapimage", CVARS_GET_VALUE<int>("mapimage"));

    add("modes", VideoModes());
    addI("vmode", iVidMode);
    addI("dispmode", DisplayMode(bWindowed, iStyle));
    addB("unsafe", CVARS_GET_VALUE<bool>("show_unsafe_resolutions"));
    addB("fsmin", bFsMin);
    add("monitors", Monitors());
    addI("monitor", CVARS_GET_VALUE<int>("cml_monitor") >= 0 ? CVARS_GET_VALUE<int>("cml_monitor") : static_cast<int>(gs->GetCurrentAdapter()));
    addB("savepw", CVARS_GET_VALUE<bool>("save_server_passwords"));
    addI("fps", CVARS_GET_VALUE<int>("fps_limit"));
    addI("fov", CVARS_GET_VALUE<int>("fov"));
    addI("draw", static_cast<int>((gs->GetDrawDistance() - 0.925f) / 0.875f * 100.0f + 0.5f));
    addI("bright", static_cast<int>(gs->GetBrightness() / 384.0f * 100.0f + 0.5f));
    addI("fx", gs->GetFXQuality());
    addI("aniso", CVARS_GET_VALUE<int>("anisotropic"));
    addI("anisomax", MaxAnisotropic());
    addI("aa", gs->GetAntiAliasing());
    addI("aspect", CVARS_GET_VALUE<int>("aspect_ratio"));
    addB("hudmatch", CVARS_GET_VALUE<bool>("hud_match_aspect_ratio"));
    addB("shadows", CVARS_GET_VALUE<bool>("volumetric_shadows"));
    addB("grass", CVARS_GET_VALUE<bool>("grass"));
    addB("haze", CVARS_GET_VALUE<bool>("heat_haze"));
    addB("smoke", CVARS_GET_VALUE<bool>("tyre_smoke_enabled"));
    addB("pedshadows", CVARS_GET_VALUE<bool>("dynamic_ped_shadows"));
    addB("blur", CVARS_GET_VALUE<bool>("blur"));
    addB("coronas", CVARS_GET_VALUE<bool>("corona_reflections"));
    addB("hdveh", CVARS_GET_VALUE<bool>("high_detail_vehicles"));
    addB("hdped", CVARS_GET_VALUE<bool>("high_detail_peds"));
    addB("fardraw", CVARS_GET_VALUE<bool>("cml_far_draw"));
    addB("vehopt", CVARS_GET_VALUE<bool>("cml_veh_opt"));
    addI("fsr", std::max(0, std::min(CVARS_GET_VALUE<int>("cml_fsr"), 4)));
    addB("weak", CVARS_GET_VALUE<bool>("cml_weak"));
    addB("lowlat", CVARS_GET_VALUE<bool>("cml_low_latency"));
    addB("vibra", CVARS_GET_VALUE<bool>("cml_vibra"));
    addI("mouse_veh", std::max(10, std::min(CVARS_GET_VALUE<int>("cml_mouse_veh"), 300)));
    addI("mouse_aim", std::max(10, std::min(CVARS_GET_VALUE<int>("cml_mouse_aim"), 300)));
    addB("pad", GetJoystickManager()->IsJoypadConnected());
    addB("fxaa", CVARS_GET_VALUE<bool>("cml_fxaa"));
    addI("cvd", std::max(0, std::min(CVARS_GET_VALUE<int>("cml_cvd"), 3)));
    addI("tex", std::max(0, std::min(CVARS_GET_VALUE<int>("cml_tex"), 3)));
    addB("autodraw", CVARS_GET_VALUE<bool>("cml_auto_draw"));
    addB("moreobj", CVARS_GET_VALUE<bool>("cml_more_objects"));
    addB("bgfps", CVARS_GET_VALUE<bool>("cml_bg_fps"));
    addI("look_bloom", std::max(0, std::min(CVARS_GET_VALUE<int>("cml_look_bloom"), 100)));
    addI("look_vib", std::max(0, std::min(CVARS_GET_VALUE<int>("cml_look_vib"), 100)));
    addB("perfsched", CVARS_GET_VALUE<bool>("cml_perf_sched"));
    {
        const std::set<SString> addons = CmlAddonsRead();
        for (const auto& a : g_CmlAddons)
            addB(*SString("addon_%s", a.szId), addons.count(a.szId) > 0);
    }
    addB("mip", gs->IsMipMappingEnabled());

    addI("vol_master", static_cast<int>(CVARS_GET_VALUE<float>("mastervolume") * 100.0f + 0.5f));
    addI("vol_radio", static_cast<int>(UserRadio() * 100.0f + 0.5f));
    addI("vol_sfx", static_cast<int>(UserSfx() * 100.0f + 0.5f));
    addI("vol_mta", static_cast<int>(CVARS_GET_VALUE<float>("mtavolume") * 100.0f + 0.5f));
    addI("vol_voice", static_cast<int>(CVARS_GET_VALUE<float>("voicevolume") * 100.0f + 0.5f));
    addI("vol_menu", static_cast<int>(CVARS_GET_VALUE<float>("cml_menu_sfx") * 100.0f + 0.5f));
    addB("radio_eq", gs->IsRadioEqualizerEnabled());
    addB("radio_tune", gs->IsRadioAutotuneEnabled());
    addB("track_scan", gs->IsUsertrackAutoScan());
    addI("track_mode", gs->GetUsertrackMode());

    addI("mouse", static_cast<int>(gs->GetMouseSensitivity() * 100.0f + 0.5f));
    addI("aim", static_cast<int>(pController->GetVerticalAimSensitivity() * 100.0f + 0.5f));
    addB("invert", CVARS_GET_VALUE<bool>("invert_mouse"));
    addB("steer", CVARS_GET_VALUE<bool>("steer_with_mouse"));
    addB("fly", CVARS_GET_VALUE<bool>("fly_with_mouse"));
    addB("classic", CVARS_GET_VALUE<bool>("classic_controls"));

    for (const char* szColor : g_ChatColors)
    {
        SString strColor;
        CVARS_GET(szColor, strColor);
        add(szColor, JStr(strColor));
    }
    SString strScale;
    CVARS_GET("chat_scale", strScale);
    add("chat_scale", JStr(strScale));
    addI("chat_font", CVARS_GET_VALUE<int>("chat_font"));
    addI("chat_lines", CVARS_GET_VALUE<int>("chat_lines"));
    addF("chat_width", CVARS_GET_VALUE<float>("chat_width"));
    addI("chat_life", CVARS_GET_VALUE<int>("chat_line_life") / 1000);
    addI("chat_fadeout", CVARS_GET_VALUE<int>("chat_line_fade_out") / 1000);
    addI("chat_h", CVARS_GET_VALUE<int>("chat_position_horizontal"));
    addI("chat_v", CVARS_GET_VALUE<int>("chat_position_vertical"));
    addI("chat_align", CVARS_GET_VALUE<int>("chat_text_alignment"));
    addF("chat_x", CVARS_GET_VALUE<float>("chat_position_offset_x"));
    addF("chat_y", CVARS_GET_VALUE<float>("chat_position_offset_y"));

    addI("priority", CVARS_GET_VALUE<int>("process_priority"));
    addI("stream", CVARS_GET_VALUE<int>("streaming_memory"));
    addI("streammin", g_pCore->GetMinStreamingMemory());
    addI("streammax", g_pCore->GetMaxStreamingMemory());
    addB("affinity", CVARS_GET_VALUE<bool>("process_cpu_affinity"));
    addI("clothes", CVARS_GET_VALUE<int>("fast_clothes_loading"));
    addI("bspeed", CVARS_GET_VALUE<int>("browser_speed"));
    addI("single", CVARS_GET_VALUE<int>("single_download"));
    addI("panim", CVARS_GET_VALUE<int>("progress_animation"));
    addB("bgpu", CVARS_GET_VALUE<bool>("browser_enable_gpu"));
    addB("bshared", CVARS_GET_VALUE<bool>("browser_gpu_panels"));
    addB("dpi", CVARS_GET_VALUE<bool>("process_dpi_aware"));
    return out + "}";
}

namespace
{
    bool  g_bCmlFarAutoOff = false;
    bool  g_bCmlFarLocked = false;
    int   g_iCmlFarLow = 0;
    int   g_iCmlFarHigh = 0;
    DWORD g_dwCmlFarOffAt = 0;
    DWORD g_dwCmlFarOnAt = 0;

    void CmlFarAutoReset()
    {
        g_bCmlFarAutoOff = false;
        g_bCmlFarLocked = false;
        g_iCmlFarLow = 0;
        g_iCmlFarHigh = 0;
        g_dwCmlFarOnAt = 0;
    }
}

bool CCmlSettings::Set(const SString& strKey, const SString& strValue, SString& strOutError)
{
    CGameSettings*            gs = GS();
    CControllerConfigManager* pController = Controller();
    bool                      b = false;
    int                       i = 0;
    float                     f = 0.0f;
    bool                      bOk = false;

    if (strKey == "perfsched")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("cml_perf_sched", b);
        ApplyPerfSched();
        ms_bDirty = true;
        ms_ulSaveAt = GetTickCount32() + 600;
        return true;
    }

    if (strKey.BeginsWith("addon_"))
    {
        const SString strId = strKey.SubStr(6);
        bool          bKnown = false;
        for (const auto& a : g_CmlAddons)
            bKnown |= strId == a.szId;
        if (!bKnown || !ParseBool(strValue, b))
            return false;
        std::set<SString> ids = CmlAddonsRead();
        if (b)
            ids.insert(strId);
        else
            ids.erase(strId);
        CmlAddonsWrite(ids);
        if (strId == "dxvk")
            FileSave(PathJoin(CmlAddonsDir(), "dxvk_amd.flag"), "1");
        return true;
    }

    for (const auto& bc : g_BoolCvars)
    {
        if (strKey == bc.szKey)
        {
            if (!ParseBool(strValue, b))
                return false;
            CVARS_SET(bc.szCvar, b);
            if (strKey.BeginsWith("pfx_") || strKey.EndsWith("_on"))
                RefreshPostFx();
            if (strKey == "look")
                WorldLook::Refresh();
            bOk = true;
            break;
        }
    }

    for (const auto& p : g_PostFx)
    {
        if (!bOk && strKey == p.szKey)
        {
            if (!ParseFloat(strValue, 0.5f, 2.0f, f))
                return false;
            CVARS_SET(p.szCvar, f);
            RefreshPostFx();
            bOk = true;
        }
    }

    for (const char* szColor : g_ChatColors)
    {
        if (!bOk && strKey == szColor)
        {
            SString strColor;
            bool    bText = strKey == "chat_text_color" || strKey == "chat_input_text_color";
            if (!ParseColor(strValue, strColor, bText ? 128 : 0))
                return false;
            CVARS_SET(szColor, strColor);
            bOk = true;
        }
    }

    if (!bOk && strKey == "nick")
    {
        if (!CCore::GetSingleton().IsValidNick(strValue.c_str()))
        {
            strOutError = "Nick może mieć od 1 do 22 znaków, bez spacji i polskich liter.";
            return false;
        }
        if (CModManager::GetSingleton().IsLoaded())
        {
            SString strOld;
            CVARS_GET("nick", strOld);
            if (strOld != strValue)
                CCore::GetSingleton().GetCommands()->Execute("nick", strValue.c_str());
        }
        else
            CVARS_SET("nick", strValue);
    }
    else if (strKey == "transferbox")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("always_show_transferbox", b);
        g_pCore->GetModManager()->TriggerCommand(mtasa::CMD_ALWAYS_SHOW_TRANSFERBOX, b);
    }
    else if (strKey == "discord")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("allow_discord_rpc", b);
        if (auto discord = g_pCore->GetDiscord())
        {
            discord->SetDiscordRPCEnabled(b);
            if (b)
            {
                if (g_pCore->IsConnected())
                {
                    discord->SetPresenceDetails(g_pCore->GetLastConnectedServerName().c_str(), false);
                    discord->SetPresenceState(_("In-game"), false);
                }
                else
                    discord->SetPresenceState(_("Main menu"), false);
            }
        }
    }
    else if (strKey == "steam")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("allow_steam_client", b);
        if (b)
            g_pCore->GetSteamClient()->Connect();
    }
    else if (strKey == "photos")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("photosaving", b);
        CScreenShot::SetPhotoSavingInsideDocuments(b);
    }
    else if (strKey == "mapalpha")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        CVARS_SET("mapalpha", static_cast<int>(i * 255 / 100.0f + 0.5f));
    }
    else if (strKey == "mapimage")
    {
        if (!ParseInt(strValue, 0, 1, i))
            return false;
        CVARS_SET("mapimage", i);
    }
    else if (strKey == "video")
    {
        std::vector<SString> parts;
        strValue.Split(" ", parts);
        int iMode = 0, iDisp = 0;
        if (parts.size() != 2 || !ParseInt(parts[0], 1, 4096, iMode) || !ParseInt(parts[1], 0, 3, iDisp))
            return false;
        int  iCur = 0, iStyle = 0;
        bool bWin = false, bFsMin = false;
        GetVideoModeManager()->GetNextVideoMode(iCur, bWin, bFsMin, iStyle);
        const bool bNextWindowed = iDisp == 1;
        const int  iNextStyle = iDisp == 2 ? FULLSCREEN_BORDERLESS : iDisp == 3 ? FULLSCREEN_BORDERLESS_KEEP_RES : bNextWindowed ? iStyle : FULLSCREEN_STANDARD;
        if (GetVideoModeManager()->SetVideoMode(iMode, bNextWindowed, bFsMin, iNextStyle))
            ms_bRestart = true;
    }
    else if (strKey == "unsafe")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("show_unsafe_resolutions", b);
    }
    else if (strKey == "monitor")
    {
        if (!ParseInt(strValue, 0, std::max(0, MonitorCount() - 1), i))
            return false;
        CVARS_SET("cml_monitor", i);
        if (i != static_cast<int>(GS()->GetCurrentAdapter()))
            ms_bRestart = true;
    }
    else if (strKey == "savepw")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("save_server_passwords", b);
        if (!b)
            g_pCore->GetSingleton().GetLocalGUI()->GetMainMenu()->GetServerBrowser()->ClearServerPasswords();
    }
    else if (strKey == "fsmin")
    {
        if (!ParseBool(strValue, b))
            return false;
        int  iCur = 0, iStyle = 0;
        bool bWin = false, bOld = false;
        GetVideoModeManager()->GetNextVideoMode(iCur, bWin, bOld, iStyle);
        GetVideoModeManager()->SetVideoMode(iCur, bWin, b, iStyle);
    }
    else if (strKey == "fps")
    {
        if (!ParseInt(strValue, 0, 1000, i) || (i > 0 && i < 45))
            return false;
        CVARS_SET("fps_limit", i);
        CCore::GetSingleton().RecalculateFrameRateLimit(-1, false);
    }
    else if (strKey == "fov")
    {
        if (!ParseInt(strValue, 70, 90, i) || i % 5)
            return false;
        CVARS_SET("fov", i);
        gs->UpdateFieldOfViewFromSettings();
    }
    else if (strKey == "draw")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        gs->SetDrawDistance(i / 100.0f * 0.875f + 0.925f);
    }
    else if (strKey == "bright")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        gs->SetBrightness(static_cast<unsigned int>(i / 100.0f * 384.0f + 0.5f));
    }
    else if (strKey == "fx")
    {
        if (!ParseInt(strValue, 0, 3, i))
            return false;
        gs->SetFXQuality(i);
    }
    else if (strKey == "aniso")
    {
        if (!ParseInt(strValue, 0, std::max(0, MaxAnisotropic()), i))
            return false;
        CVARS_SET("anisotropic", i);
    }
    else if (strKey == "aa")
    {
        if (!ParseInt(strValue, 1, 4, i))
            return false;
        if (static_cast<int>(gs->GetAntiAliasing()) != i)
            ms_bRestart = true;
        gs->SetAntiAliasing(i, true);
    }
    else if (strKey == "weak" || strKey == "autodraw" || strKey == "moreobj" || strKey == "bgfps" || strKey == "lowlat" || strKey == "vibra")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET(strKey == "weak"       ? "cml_weak"
                  : strKey == "autodraw" ? "cml_auto_draw"
                  : strKey == "moreobj"  ? "cml_more_objects"
                  : strKey == "bgfps"    ? "cml_bg_fps"
                  : strKey == "lowlat"   ? "cml_low_latency"
                                         : "cml_vibra",
                  b);
    }
    else if (strKey == "mouse_veh" || strKey == "mouse_aim")
    {
        if (!ParseInt(strValue, 10, 300, i))
            return false;
        CVARS_SET(strKey == "mouse_veh" ? "cml_mouse_veh" : "cml_mouse_aim", i);
    }
    else if (strKey == "fxaa")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("cml_fxaa", b);
        WorldLook::RefreshFxaa();
    }
    else if (strKey == "cvd")
    {
        if (!ParseInt(strValue, 0, 3, i))
            return false;
        CVARS_SET("cml_cvd", i);
    }
    else if (strKey == "tex")
    {
        if (!ParseInt(strValue, 0, 3, i))
            return false;
        CVARS_SET("cml_tex", i);
    }
    else if (strKey == "fsr")
    {
        if (!ParseInt(strValue, 0, 4, i))
            return false;
        CVARS_SET("cml_fsr", i);
        WorldUpscale::SetMode(i);
    }
    else if (strKey == "look_bloom" || strKey == "look_vib")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        CVARS_SET(strKey == "look_bloom" ? "cml_look_bloom" : "cml_look_vib", i);
        WorldLook::Refresh();
    }
    else if (strKey == "aspect" || strKey == "hudmatch")
    {
        if (strKey == "aspect")
        {
            if (!ParseInt(strValue, 0, 3, i))
                return false;
            CVARS_SET("aspect_ratio", i);
        }
        else
        {
            if (!ParseBool(strValue, b))
                return false;
            CVARS_SET("hud_match_aspect_ratio", b);
        }
        gs->SetAspectRatio(static_cast<eAspectRatio>(CVARS_GET_VALUE<int>("aspect_ratio")), CVARS_GET_VALUE<bool>("hud_match_aspect_ratio"));
    }
    else if (strKey == "shadows" || strKey == "grass" || strKey == "haze" || strKey == "smoke" || strKey == "pedshadows" || strKey == "blur" ||
             strKey == "coronas" || strKey == "hdveh" || strKey == "hdped" || strKey == "mip" || strKey == "fardraw" || strKey == "vehopt")
    {
        if (!ParseBool(strValue, b))
            return false;
        if (strKey == "shadows")
        {
            CVARS_SET("volumetric_shadows", b);
            gs->SetVolumetricShadowsEnabled(b);
        }
        else if (strKey == "grass")
        {
            CVARS_SET("grass", b);
            gs->SetGrassEnabled(b);
        }
        else if (strKey == "haze")
        {
            CVARS_SET("heat_haze", b);
            g_pCore->GetMultiplayer()->SetHeatHazeEnabled(b);
        }
        else if (strKey == "smoke")
        {
            CVARS_SET("tyre_smoke_enabled", b);
            g_pCore->GetMultiplayer()->SetTyreSmokeEnabled(b);
        }
        else if (strKey == "pedshadows")
        {
            CVARS_SET("dynamic_ped_shadows", b);
            gs->SetDynamicPedShadowsEnabled(b);
        }
        else if (strKey == "blur")
        {
            CVARS_SET("blur", b);
            gs->ResetBlurEnabled();
        }
        else if (strKey == "coronas")
        {
            CVARS_SET("corona_reflections", b);
            gs->ResetCoronaReflectionsEnabled();
        }
        else if (strKey == "hdveh")
        {
            CVARS_SET("high_detail_vehicles", b);
            gs->ResetVehiclesLODDistance(false);
        }
        else if (strKey == "hdped")
        {
            CVARS_SET("high_detail_peds", b);
            gs->ResetPedsLODDistance(false);
        }
        else if (strKey == "fardraw")
        {
            CVARS_SET("cml_far_draw", b);
            CmlFarAutoReset();
            ApplyFarDraw();
        }
        else if (strKey == "vehopt")
        {
            CVARS_SET("cml_veh_opt", b);
            ApplyVehicleOptimization();
        }
        else
        {
            gs->SetMipMappingEnabled(b);
        }
    }
    else if (strKey == "vol_master" || strKey == "vol_radio" || strKey == "vol_sfx" || strKey == "vol_mta" || strKey == "vol_voice" || strKey == "vol_menu")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        const float fVol = i / 100.0f;
        if (strKey == "vol_master")
        {
            const float fRadio = UserRadio(), fSfx = UserSfx();
            CVARS_SET("mastervolume", fVol);
            ApplyRadio(fRadio);
            ApplySfx(fSfx);
        }
        else if (strKey == "vol_radio")
            ApplyRadio(fVol);
        else if (strKey == "vol_sfx")
            ApplySfx(fVol);
        else if (strKey == "vol_mta")
            CVARS_SET("mtavolume", fVol);
        else if (strKey == "vol_menu")
            CVARS_SET("cml_menu_sfx", fVol);
        else
            CVARS_SET("voicevolume", fVol);
    }
    else if (strKey == "radio_eq" || strKey == "radio_tune" || strKey == "track_scan")
    {
        if (!ParseBool(strValue, b))
            return false;
        if (strKey == "radio_eq")
            gs->SetRadioEqualizerEnabled(b);
        else if (strKey == "radio_tune")
            gs->SetRadioAutotuneEnabled(b);
        else
            gs->SetUsertrackAutoScan(b);
    }
    else if (strKey == "track_mode")
    {
        if (!ParseInt(strValue, 0, 2, i))
            return false;
        gs->SetUsertrackMode(i);
    }
    else if (strKey == "mouse")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        gs->SetMouseSensitivity(i / 100.0f);
    }
    else if (strKey == "aim")
    {
        if (!ParseInt(strValue, 0, 100, i))
            return false;
        pController->SetVerticalAimSensitivity(i / 100.0f);
        CVARS_SET("vertical_aim_sensitivity", pController->GetVerticalAimSensitivityRawValue());
    }
    else if (strKey == "invert" || strKey == "steer" || strKey == "fly" || strKey == "classic")
    {
        if (!ParseBool(strValue, b))
            return false;
        if (strKey == "invert")
        {
            CVARS_SET("invert_mouse", b);
            pController->SetMouseInverted(b);
        }
        else if (strKey == "steer")
        {
            CVARS_SET("steer_with_mouse", b);
            pController->SetSteerWithMouse(b);
        }
        else if (strKey == "fly")
        {
            CVARS_SET("fly_with_mouse", b);
            pController->SetFlyWithMouse(b);
        }
        else
        {
            CVARS_SET("classic_controls", b);
            pController->SetClassicControls(b);
        }
    }
    else if (strKey == "chat_scale")
    {
        std::vector<SString> parts;
        strValue.Split(" ", parts);
        float fx = 0, fy = 0;
        if (parts.size() != 2 || !ParseFloat(parts[0], 0.5f, 3.0f, fx) || !ParseFloat(parts[1], 0.5f, 3.0f, fy))
            return false;
        CVARS_SET("chat_scale", SString("%.2f %.2f", fx, fy));
    }
    else if (strKey == "chat_font" || strKey == "chat_lines" || strKey == "chat_life" || strKey == "chat_fadeout" || strKey == "chat_h" ||
             strKey == "chat_v" || strKey == "chat_align")
    {
        struct
        {
            const char* szKey;
            const char* szCvar;
            int         iMin, iMax, iMul;
        } map[] = {{"chat_font", "chat_font", 0, 3, 1},
                   {"chat_lines", "chat_lines", 3, 62, 1},
                   {"chat_life", "chat_line_life", 1, 3600, 1000},
                   {"chat_fadeout", "chat_line_fade_out", 1, 60, 1000},
                   {"chat_h", "chat_position_horizontal", 0, 2, 1},
                   {"chat_v", "chat_position_vertical", 0, 2, 1},
                   {"chat_align", "chat_text_alignment", 0, 1, 1}};
        for (const auto& m : map)
        {
            if (strKey == m.szKey)
            {
                if (!ParseInt(strValue, m.iMin, m.iMax, i))
                    return false;
                CVARS_SET(m.szCvar, i * m.iMul);
            }
        }
    }
    else if (strKey == "chat_width" || strKey == "chat_x" || strKey == "chat_y")
    {
        const bool bWidth = strKey == "chat_width";
        if (!ParseFloat(strValue, bWidth ? 0.5f : -1.0f, bWidth ? 4.0f : 1.0f, f))
            return false;
        CVARS_SET(bWidth ? "chat_width" : strKey == "chat_x" ? "chat_position_offset_x" : "chat_position_offset_y", f);
    }
    else if (strKey == "priority")
    {
        if (!ParseInt(strValue, 0, 2, i))
            return false;
        CVARS_SET("process_priority", i);
        const DWORD classes[] = {NORMAL_PRIORITY_CLASS, ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS};
        SetPriorityClass(GetCurrentProcess(), classes[i]);
    }
    else if (strKey == "stream")
    {
        if (!ParseInt(strValue, g_pCore->GetMinStreamingMemory(), g_pCore->GetMaxStreamingMemory(), i))
            return false;
        CVARS_SET("streaming_memory", i);
    }
    else if (strKey == "affinity")
    {
        if (!ParseBool(strValue, b))
            return false;
        CVARS_SET("process_cpu_affinity", b);
        DWORD_PTR mask = 0, sys = 0;
        HANDLE    process = GetCurrentProcess();
        if (b && GetProcessAffinityMask(process, &mask, &sys))
            SetProcessAffinityMask(process, mask & ~1);
        else if (!b)
        {
            SYSTEM_INFO info;
            GetSystemInfo(&info);
            SetProcessAffinityMask(process, (static_cast<DWORD_PTR>(1) << info.dwNumberOfProcessors) - 1);
        }
    }
    else if (strKey == "clothes")
    {
        if (!ParseInt(strValue, 0, 2, i))
            return false;
        CVARS_SET("fast_clothes_loading", i);
        g_pCore->GetMultiplayer()->SetFastClothesLoading(static_cast<CMultiplayer::EFastClothesLoading>(i));
    }
    else if (strKey == "bspeed" || strKey == "single" || strKey == "panim")
    {
        const int iMax = strKey == "bspeed" ? 2 : 1;
        if (!ParseInt(strValue, 0, iMax, i))
            return false;
        CVARS_SET(strKey == "bspeed" ? "browser_speed" : strKey == "single" ? "single_download" : "progress_animation", i);
    }
    else if (strKey == "bgpu" || strKey == "bshared" || strKey == "dpi")
    {
        if (!ParseBool(strValue, b))
            return false;
        const char* szCvar = strKey == "bgpu" ? "browser_enable_gpu" : strKey == "bshared" ? "browser_gpu_panels" : "process_dpi_aware";
        if (CVARS_GET_VALUE<bool>(szCvar) != b)
            ms_bRestart = true;
        CVARS_SET(szCvar, b);
    }
    else if (!bOk)
        return false;

    ms_bDirty = true;
    ms_ulSaveAt = GetTickCount32() + 600;
    return true;
}

void CCmlSettings::Pulse()
{
    PulseAutoDraw();
    if (!ms_bDirty || GetTickCount32() < ms_ulSaveAt || GetForegroundWindow() != CCore::GetSingleton().GetHookedWindow())
        return;
    Flush();
}

void CCmlSettings::Flush()
{
    if (!ms_bDirty)
        return;
    ms_bDirty = false;
    if (CSettings* p = NativeSettings())
    {
        const float fRadio = p->CmlGetRadioVolume(), fSfx = p->CmlGetSFXVolume();
        p->ResetGTAVolume();
        ApplyRadio(fRadio);
        ApplySfx(fSfx);
    }
    else
        GS()->Save();
    CCore::GetSingleton().SaveConfig();
}

void CCmlSettings::ApplyVolumes(bool bLoaded)
{
    CSettings* p = NativeSettings();
    if (!p)
        return;
    float fRadio = CVARS_GET_VALUE<float>("cml_vol_radio");
    float fSfx = CVARS_GET_VALUE<float>("cml_vol_sfx");
    if (fRadio < 0.0f && bLoaded)
        fRadio = GS()->GetRadioVolume() / 64.0f;
    if (fSfx < 0.0f && bLoaded)
        fSfx = GS()->GetSFXVolume() / 64.0f;
    if (fRadio >= 0.0f)
        ApplyRadio(fRadio);
    if (fSfx >= 0.0f)
        ApplySfx(fSfx);
}

void CCmlSettings::Restart()
{
    Flush();
    if (g_pCore->IsConnected())
    {
        SString strHost;
        int     iPort = 0;
        CVARS_GET("host", strHost);
        CVARS_GET("port", iPort);
        if (!strHost.empty() && strHost.length() <= 64 && iPort > 0 && iPort <= 65535)
            SetPostUpdateConnect(SString("%s:%d", *strHost, iPort));
    }
    SetOnQuitCommand("restart");
    CCore::GetSingleton().Quit();
}

extern SBindableGTAControl g_bcControls[];

namespace
{
    SString BindCmdId(const CCommandBind* pBind) { return pBind->command + "|" + pBind->arguments + "|" + pBind->resource; }

    bool BindKeyAllowed(const SBindableKey* pKey)
    {
        if (!pKey)
            return false;
        const SString k = pKey->szKey;
        return !k.BeginsWith("joy") && !k.BeginsWith("axis_") && !k.BeginsWith("pov_");
    }

    bool BindIsMovement(const SBindableGTAControl* pControl)
    {
        static const char* const szNames[] = {"forwards", "backwards", "left", "right", "jump", "sprint", "crouch", "walk"};
        for (const char* szName : szNames)
            if (strcmp(pControl->szControl, szName) == 0)
                return true;
        return false;
    }

    SBindableGTAControl* FindControl(const SString& strName)
    {
        for (int i = 0; *g_bcControls[i].szControl; ++i)
            if (strName == g_bcControls[i].szControl)
                return &g_bcControls[i];
        return nullptr;
    }
}

namespace
{
    float g_fCmlDrawScale = 1.0f;
    DWORD g_dwCmlDrawAt = 0;
    DWORD g_dwCmlDrawSince = 0;
    int   g_iCmlDrawFrames = 0;
    int   g_iCmlDrawGood = 0;
}

void CCmlSettings::PulseAutoDraw()
{
    float* pLodScale = reinterpret_cast<float*>(0x8CD800);
    const bool bWeak = CVARS_GET_VALUE<bool>("cml_weak");
    const bool bAuto = (bWeak || CVARS_GET_VALUE<bool>("cml_auto_draw")) && CCore::GetSingleton().IsConnected();
    const bool bOn = bAuto && CCore::GetSingleton().IsFocused();
    if (!bOn)
    {
        if (g_fCmlDrawScale < 1.0f)
        {
            g_fCmlDrawScale = 1.0f;
            *pLodScale = GS()->GetDrawDistance();
        }
        if (!bAuto && (g_bCmlFarAutoOff || g_bCmlFarLocked))
        {
            const bool bWasOff = g_bCmlFarAutoOff;
            CmlFarAutoReset();
            if (bWasOff)
                ApplyFarDraw();
        }
        g_dwCmlDrawAt = 0;
        return;
    }
    const DWORD dwNow = static_cast<DWORD>(GetTickCount32());
    if (g_dwCmlDrawAt == 0)
    {
        g_dwCmlDrawAt = dwNow;
        g_dwCmlDrawSince = dwNow;
        g_iCmlDrawFrames = 0;
        g_iCmlDrawGood = 0;
    }
    ++g_iCmlDrawFrames;
    const DWORD dwSpan = dwNow - g_dwCmlDrawAt;
    if (dwSpan >= 1000)
    {
        const float fFps = g_iCmlDrawFrames * 1000.0f / dwSpan;
        g_dwCmlDrawAt = dwNow;
        g_iCmlDrawFrames = 0;
        const int   iLimit = CVARS_GET_VALUE<int>("fps_limit");
        const float fLow = iLimit > 0 ? std::min(35.0f, iLimit * 0.75f) : 35.0f;
        const float fHigh = iLimit > 0 ? std::min(50.0f, iLimit * 0.9f) : 50.0f;
        const float fFloor = bWeak ? 0.45f : 0.6f;
        const bool  bFarOn = CVARS_GET_VALUE<bool>("cml_far_draw") && !g_bCmlFarAutoOff;
        const bool  bFarReady = dwNow - g_dwCmlDrawSince >= 15000;
        const float fFarLow = iLimit > 0 ? std::min(50.0f, iLimit * 0.85f) : 50.0f;
        const float fFarHigh = iLimit > 0 ? std::min(fFarLow * 1.6f, iLimit * 0.97f) : fFarLow * 1.6f;
        if (bFarOn && bFarReady)
        {
            g_iCmlFarHigh = 0;
            g_iCmlFarLow = fFps < fFarLow ? g_iCmlFarLow + 1 : 0;
            if (g_iCmlFarLow >= 3)
            {
                g_bCmlFarAutoOff = true;
                g_iCmlFarLow = 0;
                g_dwCmlFarOffAt = dwNow;
                if (g_dwCmlFarOnAt && dwNow - g_dwCmlFarOnAt < 60000)
                    g_bCmlFarLocked = true;
                ApplyFarDraw();
                g_iCmlDrawGood = 0;
                CCore::GetSingleton().GetConsole()->Echo(SString("Daleki zasięg rysowania wyłączony, bo gra miała %d klatek na sekundę.", static_cast<int>(fFps)));
            }
        }
        else if (!bFarOn && bFarReady && g_bCmlFarAutoOff && !g_bCmlFarLocked && g_fCmlDrawScale >= 1.0f && dwNow - g_dwCmlFarOffAt >= 60000)
        {
            g_iCmlFarHigh = fFps >= fFarHigh ? g_iCmlFarHigh + 1 : 0;
            if (g_iCmlFarHigh >= 10)
            {
                g_bCmlFarAutoOff = false;
                g_iCmlFarHigh = 0;
                g_dwCmlFarOnAt = dwNow;
                ApplyFarDraw();
                CCore::GetSingleton().GetConsole()->Echo("Daleki zasięg rysowania znowu włączony.");
            }
        }
        if (!bFarOn && fFps < fLow)
        {
            g_fCmlDrawScale = std::max(fFloor, g_fCmlDrawScale - (fFps < fLow * 0.7f ? 0.15f : 0.08f));
            g_iCmlDrawGood = 0;
        }
        else if (fFps >= fHigh && g_fCmlDrawScale < 1.0f && ++g_iCmlDrawGood >= 4)
        {
            g_fCmlDrawScale = std::min(1.0f, g_fCmlDrawScale + 0.05f);
            g_iCmlDrawGood = 2;
        }
        else if (fFps < fHigh)
            g_iCmlDrawGood = 0;
    }
    const float fUser = GS()->GetDrawDistance();
    const float fWant = fUser * g_fCmlDrawScale;
    if (*pLodScale != fWant)
        *pLodScale = fWant;
}

void CCmlSettings::ApplyFarDraw()
{
    const bool  bEnabled = CVARS_GET_VALUE<bool>("cml_far_draw") && !g_bCmlFarAutoOff;
    const float fNormal = CCore::GetSingleton().GetGame()->SetFarDrawDistance(bEnabled);
    CCore::GetSingleton().GetMultiplayer()->SetFarDrawDistance(bEnabled, fNormal);
}

void CCmlSettings::ApplyVehicleOptimization()
{
    const bool bEnabled = CVARS_GET_VALUE<bool>("cml_veh_opt");
    CCore::GetSingleton().GetGame()->SetVehicleMaterialMerge(bEnabled);
}

SString CCmlSettings::BindsJson()
{
    CKeyBindsInterface* pBinds = CCore::GetSingleton().GetKeyBinds();
    SString             out = "{\"controls\":[";
    for (int i = 0; *g_bcControls[i].szControl; ++i)
    {
        SBindableGTAControl* pControl = &g_bcControls[i];
        SString              strKeys;
        int                  n = 0;
        for (auto& bind : *pBinds)
        {
            if (bind->isBeingDeleted || bind->type != KeyBindType::GTA_CONTROL || !bind->boundKey)
                continue;
            if (static_cast<CGTAControlBind*>(bind.get())->control != pControl)
                continue;
            if (n++)
                strKeys += ",";
            strKeys += JStr(bind->boundKey->szKey);
            if (n >= 4)
                break;
        }
        if (i)
            out += ",";
        out += SString("{\"c\":%s,\"t\":%d,\"k\":[%s]}", *JStr(pControl->szControl), static_cast<int>(pControl->controlType), *strKeys);
    }
    out += "],\"commands\":[";
    std::vector<SString> seen;
    for (auto& bind : *pBinds)
    {
        if (bind->isBeingDeleted || bind->type != KeyBindType::COMMAND || !bind->boundKey)
            continue;
        auto* pCmd = static_cast<CCommandBind*>(bind.get());
        if (!pCmd->triggerState)
            continue;
        const SString strId = BindCmdId(pCmd);
        if (std::find(seen.begin(), seen.end(), strId) != seen.end())
            continue;
        if (seen.size() >= 300)
            break;
        if (!seen.empty())
            out += ",";
        seen.push_back(strId);
        out += SString("{\"id\":%s,\"cmd\":%s,\"args\":%s,\"res\":%s,\"k\":%s}", *JStr(strId), *JStr(pCmd->command), *JStr(pCmd->arguments), *JStr(pCmd->resource), *JStr(pCmd->boundKey->szKey));
    }
    out += "]}";
    return out;
}

bool CCmlSettings::BindApply(const SString& strKind, const SString& strName, int iSlot, const SString& strKey, SString& strOutError)
{
    CKeyBindsInterface* pBinds = CCore::GetSingleton().GetKeyBinds();

    if (strKind == "default")
    {
        pBinds->LoadDefaultBinds();
    }
    else if (strKind == "control")
    {
        SBindableGTAControl* pControl = FindControl(strName);
        if (!pControl || iSlot < 0 || iSlot > 1)
        {
            strOutError = "Nieznane sterowanie.";
            return false;
        }
        const SBindableKey* pNewKey = strKey.empty() ? nullptr : pBinds->GetBindableFromKey(strKey);
        if (!strKey.empty() && !BindKeyAllowed(pNewKey))
        {
            strOutError = "Tego klawisza nie da się przypisać.";
            return false;
        }
        std::vector<SString> keys;
        for (auto& bind : *pBinds)
        {
            if (bind->isBeingDeleted || bind->type != KeyBindType::GTA_CONTROL || !bind->boundKey)
                continue;
            if (static_cast<CGTAControlBind*>(bind.get())->control == pControl)
                keys.push_back(bind->boundKey->szKey);
        }
        for (const SString& k : keys)
            pBinds->RemoveGTAControl(k, pControl->szControl);
        if (static_cast<int>(keys.size()) > iSlot)
            keys.erase(keys.begin() + iSlot);
        if (pNewKey)
        {
            const SString strNew = pNewKey->szKey;
            keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const SString& k) { return k.CompareI(strNew); }), keys.end());
            keys.insert(keys.begin() + std::min<size_t>(iSlot, keys.size()), strNew);
            if (BindIsMovement(pControl))
            {
                for (int i = 0; *g_bcControls[i].szControl; ++i)
                {
                    SBindableGTAControl* pOther = &g_bcControls[i];
                    if (pOther == pControl || !BindIsMovement(pOther) || !pBinds->RemoveGTAControl(strNew, pOther->szControl))
                        continue;
                    pOther->bState = false;
                    if (!strOutError.empty())
                        strOutError += ",";
                    strOutError += static_cast<const char*>(pOther->szControl);
                }
            }
        }
        for (const SString& k : keys)
            pBinds->AddGTAControl(k, pControl->szControl);
    }
    else if (strKind == "command")
    {
        const SBindableKey* pNewKey = strKey.empty() ? nullptr : pBinds->GetBindableFromKey(strKey);
        if (!strKey.empty() && !BindKeyAllowed(pNewKey))
        {
            strOutError = "Tego klawisza nie da się przypisać.";
            return false;
        }
        const SBindableKey* pOldKey = nullptr;
        for (auto& bind : *pBinds)
        {
            if (bind->isBeingDeleted || bind->type != KeyBindType::COMMAND || !bind->boundKey)
                continue;
            auto* pCmd = static_cast<CCommandBind*>(bind.get());
            if (pCmd->triggerState && BindCmdId(pCmd) == strName)
            {
                pOldKey = pCmd->boundKey;
                break;
            }
        }
        if (!pOldKey)
        {
            strOutError = "Ta komenda nie ma już przypisanego klawisza.";
            return false;
        }
        std::vector<CCommandBind*> targets;
        for (auto& bind : *pBinds)
        {
            if (bind->isBeingDeleted || bind->type != KeyBindType::COMMAND || bind->boundKey != pOldKey)
                continue;
            auto* pCmd = static_cast<CCommandBind*>(bind.get());
            if (pCmd->command == strName.substr(0, strName.find('|')) && pCmd->resource == strName.substr(strName.rfind('|') + 1))
                targets.push_back(pCmd);
        }
        for (CCommandBind* pCmd : targets)
        {
            if (pNewKey)
                pBinds->UserChangeCommandBoundKey(pCmd, pNewKey);
            else
                pBinds->UserRemoveCommandBoundKey(pCmd);
        }
    }
    else
    {
        strOutError = "Nieznana akcja.";
        return false;
    }

    ms_bDirty = true;
    ms_ulSaveAt = GetTickCount32() + 600;
    return true;
}
