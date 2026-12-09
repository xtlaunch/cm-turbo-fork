#pragma once

class CCmlSettings
{
public:
    static SString Json();
    static bool    Set(const SString& strKey, const SString& strValue, SString& strOutError);
    static void    Pulse();
    static void    Flush();
    static void    ApplyVolumes(bool bLoaded);
    static void    ApplyFarDraw();
    static void    PulseAutoDraw();
    static void    ApplyVehicleOptimization();
    static void    LoadAddons();
    static void*   DxvkCreate9Proc();
    static void    AddonsBooted();
    static void    ApplyPerfSched();
    static void    Restart();
    static SString BindsJson();
    static bool    BindApply(const SString& strKind, const SString& strName, int iSlot, const SString& strKey, SString& strOutError);

private:
    static bool          ms_bDirty;
    static bool          ms_bRestart;
    static unsigned long ms_ulSaveAt;
};
