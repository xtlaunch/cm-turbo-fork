#include "StdInc.h"
#include "CMultiplayerSA_CmlProf.h"

extern CCoreInterface* g_pCore;

namespace
{
    struct SCmlSite
    {
        DWORD dwRet;
        DWORD dwTarget;
        int   iSection;
    };

    constexpr int MAX_SITES = 8;
    constexpr int MAX_DEPTH = 32;

    SCmlSite                  g_Sites[MAX_SITES];
    int                       g_iSites = 0;
    DWORD                     g_dwRetStack[MAX_DEPTH];
    int                       g_iRetDepth = 0;
    bool                      g_bOpen[MAX_DEPTH];
    int                       g_iOpenDepth = 0;
    const volatile bool*      g_pFlag = nullptr;
    DWORD                     g_dwCmlTarget = 0;
    DWORD                     g_dwCmlRet = 0;

    inline bool ProfActive()
    {
        if (!g_pFlag)
        {
            if (!g_pCore)
                return false;
            g_pFlag = g_pCore->CmlProfFlag();
            if (!g_pFlag)
                return false;
        }
        return *g_pFlag;
    }

    void __cdecl CmlSiteEnter(DWORD dwRet)
    {
        int iIndex = 0;
        for (int i = 0; i < g_iSites; i++)
        {
            if (g_Sites[i].dwRet == dwRet)
            {
                iIndex = i;
                break;
            }
        }
        g_dwCmlTarget = g_Sites[iIndex].dwTarget;
        if (g_iRetDepth < MAX_DEPTH)
            g_dwRetStack[g_iRetDepth] = dwRet;
        g_iRetDepth++;
        CmlProfSecBegin(g_Sites[iIndex].iSection);
    }

    void __cdecl CmlSiteLeave()
    {
        CmlProfSecEnd();
        g_iRetDepth--;
        g_dwCmlRet = g_dwRetStack[g_iRetDepth < MAX_DEPTH ? g_iRetDepth : MAX_DEPTH - 1];
    }

    void _declspec(naked) CmlSiteThunk()
    {
        _asm
        {
            pushad
            push    dword ptr [esp+32]
            call    CmlSiteEnter
            add     esp, 4
            popad
            add     esp, 4
            call    dword ptr [g_dwCmlTarget]
            pushad
            call    CmlSiteLeave
            popad
            push    dword ptr [g_dwCmlRet]
            ret
        }
    }

    void AddSite(DWORD dwSite, int iSection)
    {
        if (g_iSites >= MAX_SITES || *(BYTE*)dwSite != 0xE8)
            return;
        const DWORD dwTarget = dwSite + 5 + *(int*)(dwSite + 1);
        g_Sites[g_iSites++] = {dwSite + 5, dwTarget, iSection};
        HookInstallCall(dwSite, (DWORD)CmlSiteThunk);
    }
}

void __cdecl CmlProfSecBegin(int iSection)
{
    const bool bOn = ProfActive();
    if (bOn)
        g_pCore->CmlProfBegin(iSection, -1);
    if (g_iOpenDepth < MAX_DEPTH)
        g_bOpen[g_iOpenDepth] = bOn;
    g_iOpenDepth++;
}

void __cdecl CmlProfSecEnd()
{
    if (g_iOpenDepth <= 0)
        return;
    g_iOpenDepth--;
    if (g_iOpenDepth < MAX_DEPTH && g_bOpen[g_iOpenDepth])
        g_pCore->CmlProfEnd();
}

void CMultiplayerSA::InitHooks_CmlProf()
{
    AddSite(0x53E98B, CML_SEC_GTA_AUDIO);
    AddSite(0x53E9F9, CML_SEC_GTA_VISIBLE);
    AddSite(0x53E9FE, CML_SEC_GTA_PREP);
    AddSite(0x53EA0D, CML_SEC_GTA_PREP);
    AddSite(0x53EA12, CML_SEC_GTA_PREP);
    AddSite(0x53EABF, CML_SEC_GTA_SCENE);
    AddSite(0x53EAD3, CML_SEC_GTA_EFFECTS);
    AddSite(0x53EB12, CML_SEC_GTA_2D);
}
