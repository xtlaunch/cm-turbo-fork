/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMainMenu.cpp
 *  PURPOSE:     2D Main menu graphical user interface
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CCmlMenuWeb.h"
#include "CCmlAccount.h"
#include <game/CGame.h>
#include "CNewsBrowser.h"
#include "CDiscordRichPresence.h"

#define CORE_MTA_BG_MAX_ALPHA \
    1.00f  // ACHTUNG: Set to 1 for now due to GTA main menu showing through (no delay inserted between Entering game... and loading screen)
#define CORE_MTA_BG_INGAME_ALPHA 0.90f
#define CORE_MTA_FADER           0.05f  // 1/20

CMainMenu::CMainMenu(CGUI* pManager)
{
    m_pNewsBrowser = new CNewsBrowser();

    // Initialize
    m_pManager = pManager;
    m_bIsVisible = true;
    m_bIsFullyVisible = false;
    m_bIsIngame = true;
    //    m_bIsInSubWindow = false;
    m_fFader = 0;
    m_ucFade = FADE_INVISIBLE;
    m_bCursorAlphaReset = false;

    m_ScreenSize = m_pManager->GetResolution();

    // Submenus
    m_ServerBrowser.SetVisible(false);
    m_ServerInfo.Hide();
    m_Settings.SetVisible(false);
    m_Credits.SetVisible(false);
    m_pNewsBrowser->SetVisible(false);

    // We're not ingame
    SetIsIngame(false);

    // Discord
    if (g_pCore->GetCVars()->GetValue("allow_discord_rpc", false))
    {
        auto discord = g_pCore->GetDiscord();
        if (!discord->IsDiscordRPCEnabled())
            discord->SetDiscordRPCEnabled(true);

        discord->SetPresenceState(_("Main menu"), false);
        discord->SetPresenceStartTimestamp(0);
    }
    // Store the pointer to the graphics subsystem
    m_pGraphics = CGraphics::GetSingletonPtr();

    // Load the server lists
    CXMLNode* pConfig = CCore::GetSingletonPtr()->GetConfig();
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_FAV), CONFIG_FAVOURITE_LIST_TAG, m_ServerBrowser.GetFavouritesList());
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_REC), CONFIG_RECENT_LIST_TAG, m_ServerBrowser.GetRecentList());
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_HISTORY), CONFIG_HISTORY_LIST_TAG, m_ServerBrowser.GetHistoryList());

    // Remove unused node
    if (CXMLNode* pOldNode = pConfig->FindSubNode(CONFIG_NODE_SERVER_INT))
        pConfig->DeleteSubNode(pOldNode);

    m_pCml = new CCmlMenuWeb(this);
}

CMainMenu::~CMainMenu()
{
    SAFE_DELETE(m_pCml);
    delete m_pNewsBrowser;
    m_pNewsBrowser = nullptr;
}

static bool    CmlValidAddress(const SString& strAddr);
static SString CmlIdForConn(const SString& strConn);

namespace
{
    std::map<SString, unsigned int> g_CmlPlay;
    bool                            g_bCmlPlayLoaded = false;
    bool                            g_bCmlPlayDirty = false;
    DWORD                           g_dwCmlPlayTick = 0;
    DWORD                           g_dwCmlPlaySaveAt = 0;
    DWORD                           g_dwCmlPlayMs = 0;
    SString                         g_strCmlPlayId;

    void CmlPlayLoad()
    {
        if (g_bCmlPlayLoaded)
            return;
        g_bCmlPlayLoaded = true;
        SString strRaw;
        CVARS_GET("cml_playtime", strRaw);
        std::vector<SString> items;
        strRaw.Split(";", items);
        for (const SString& item : items)
        {
            const size_t uiEq = item.rfind('=');
            if (uiEq == std::string::npos || uiEq == 0 || uiEq > 80)
                continue;
            const unsigned long ulSec = strtoul(item.substr(uiEq + 1).c_str(), nullptr, 10);
            if (ulSec > 0 && ulSec < 0x7FFFFFFF)
                g_CmlPlay[item.substr(0, uiEq)] = static_cast<unsigned int>(ulSec);
        }
    }

    void CmlPlaySave()
    {
        if (!g_bCmlPlayDirty)
            return;
        g_bCmlPlayDirty = false;
        std::vector<std::pair<SString, unsigned int>> list(g_CmlPlay.begin(), g_CmlPlay.end());
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        if (list.size() > 40)
            list.resize(40);
        SString strOut;
        for (const auto& item : list)
            strOut += SString("%s%s=%u", strOut.empty() ? "" : ";", *item.first, item.second);
        CVARS_SET("cml_playtime", strOut);
        CCore::GetSingleton().SaveConfig();
    }
}

void CMainMenu::CmlPlayPulse()
{
    const DWORD dwNow = static_cast<DWORD>(GetTickCount32());
    const DWORD dwStep = dwNow - g_dwCmlPlayTick;
    if (g_dwCmlPlayTick && dwStep < 1000)
        return;
    g_dwCmlPlayTick = dwNow;
    CmlPlayLoad();

    SString strId;
    if (m_bIsIngame && CCore::GetSingleton().IsConnected())
    {
        SString strHost;
        int     iPort = 0;
        CVARS_GET("host", strHost);
        CVARS_GET("port", iPort);
        if (strHost == "localhost")
            strHost = "127.0.0.1";
        const SString strConn = strHost.empty() ? SString() : SString("%s:%d", *strHost, iPort);
        if (CmlValidAddress(strConn) && strHost != "127.0.0.1")
            strId = CmlIdForConn(strConn);
    }

    if (strId != g_strCmlPlayId)
    {
        g_strCmlPlayId = strId;
        g_dwCmlPlayMs = 0;
        if (strId.empty())
        {
            CmlPlaySave();
            m_bCmlListsDirty = true;
        }
        return;
    }
    if (strId.empty())
        return;

    g_dwCmlPlayMs += std::min<DWORD>(dwStep, 5000);
    if (g_dwCmlPlayMs >= 1000)
    {
        g_CmlPlay[strId] += g_dwCmlPlayMs / 1000;
        g_dwCmlPlayMs %= 1000;
        g_bCmlPlayDirty = true;
    }
    if (dwNow - g_dwCmlPlaySaveAt >= 120000)
    {
        g_dwCmlPlaySaveAt = dwNow;
        CmlPlaySave();
        m_bCmlListsDirty = true;
    }
}

void CMainMenu::Update()
{
    CmlPlayPulse();
    if (g_pCore->GetDiagnosticDebug() == EDiagnosticDebug::JOYSTICK_0000)
        m_bHideGame = false;

    if (m_bFrameDelay)
    {
        m_bFrameDelay = false;
        return;
    }

    // Get the game interface and the system state
    CGame*      pGame = CCore::GetSingleton().GetGame();
    SystemState systemState = pGame->GetSystemState();

    m_Credits.Update();
    m_Settings.Update();

    if (m_bHideGame)
        m_pGraphics->DrawRectangle(0, 0, m_ScreenSize.fX, m_ScreenSize.fY, 0xFF000000);

    CmlDrawBoot();

    // Fade in
    if (m_ucFade == FADE_IN)
    {
        // Increment the fader (use the other define if we're fading to the credits)
        m_fFader += CORE_MTA_FADER;

        float fFadeTarget = m_bIsIngame ? CORE_MTA_BG_INGAME_ALPHA : CORE_MTA_BG_MAX_ALPHA;

        if (m_fFader > 0.0f)
        {
            m_bIsVisible = true;  // Make cursor appear faster

            if (!m_bCursorAlphaReset)
            {
                CGUI* pGUI = g_pCore->GetGUI();

                if (pGUI)
                {
                    pGUI->SetCursorAlpha(1.0f);
                    m_bCursorAlphaReset = true;
                }
            }
        }

        // If the fade is complete
        if (m_fFader >= fFadeTarget)
        {
            m_ucFade = FADE_VISIBLE;
            m_bIsVisible = true;
            m_bIsFullyVisible = true;
        }
    }
    // Fade out
    else if (m_ucFade == FADE_OUT)
    {
        m_fFader -= CORE_MTA_FADER;

        if (m_fFader < 1.0f)
        {
            m_bIsVisible = false;  // Make cursor disappear faster
            m_bCursorAlphaReset = false;
        }

        // If the fade is complete
        if (m_fFader <= 0)
        {
            m_bIsFullyVisible = false;
            m_ucFade = FADE_INVISIBLE;
            m_bIsVisible = false;
        }
    }

    if (m_pCml)
    {
        float fTarget = m_bIsIngame ? CORE_MTA_BG_INGAME_ALPHA : CORE_MTA_BG_MAX_ALPHA;
        m_pCml->Pulse(m_ucFade != FADE_INVISIBLE, fTarget > 0.0f ? m_fFader / fTarget : 1.0f, CmlState());
    }

    // Force the mainmenu on if we're at GTA's mainmenu or not ingame
    if ((systemState == SystemState::GS_FRONTEND || systemState == SystemState::GS_PLAYING_GAME) && !m_bIsIngame)
    {
        if (!m_bStarted)
        {
            m_bStarted = true;

            m_pNewsBrowser->CreateHeadlines();
            GetVersionUpdater()->EnableChecking(true);

            if (!g_pCore->GetCVars()->GetValue("discord_rpc_share_data_firsttime", false) && g_pCore->GetCVars()->GetValue("allow_discord_rpc", false) &&
                !g_pCore->GetCVars()->GetValue("discord_rpc_share_data", false))
            {
                if (!CCmlMenuWeb::ShowRichPresenceConsent())
                    m_Settings.ShowRichPresenceShareDataQuestionBox();
                CVARS_SET("discord_rpc_share_data_firsttime", true);
            }
            else
                CVARS_SET("discord_rpc_share_data_firsttime", true);
        }
    }

    // If we're visible
    if (m_bIsVisible && systemState != SystemState::GS_INIT_PLAYING_GAME)
    {
        // If we're at the game's mainmenu, or ingame when m_bIsIngame is true show the background
        if (systemState == SystemState::GS_FRONTEND || systemState == SystemState::GS_PLAYING_GAME && !m_bIsIngame)
        {
            if (m_ucFade == FADE_INVISIBLE)
                Show(false);
        }
        else
        {
            if (m_ucFade == FADE_INVISIBLE)
                Show(true);
        }
    }
    else
    {
        if (m_ucFade == FADE_VISIBLE)
            Hide();
    }

    // Call subdialog pulses
    m_ServerBrowser.Update();
    m_ServerInfo.DoPulse();
}

void CMainMenu::Show(bool bOverlay)
{
    SetVisible(true, bOverlay);
}

void CMainMenu::Hide()
{
    SetVisible(false);
}

// When escape key pressed and not connected, hide these windows
void CMainMenu::OnEscapePressedOffLine()
{
    m_ServerBrowser.SetVisible(false);
    m_Credits.SetVisible(false);
    m_pNewsBrowser->SetVisible(false);
}

void CMainMenu::SetVisible(bool bVisible, bool bOverlay, bool bFrameDelay)
{
    CMultiplayer* pMultiplayer = CCore::GetSingleton().GetMultiplayer();
    CQuestionBox* pQuestionBox = CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow();
    pMultiplayer->DisablePadHandler(bVisible);

    if ((m_ucFade == FADE_VISIBLE || m_ucFade == FADE_IN) && bVisible == false)
    {
        m_ucFade = FADE_OUT;
    }
    else if ((m_ucFade == FADE_INVISIBLE || m_ucFade == FADE_OUT) && bVisible == true)
    {
        m_ucFade = FADE_IN;
    }

    // If we're hiding, hide any subwindows we might've had (prevent escaping hiding mousecursor issue)
    if (!bVisible)
    {
        m_bFrameDelay = bFrameDelay;
        m_ServerBrowser.SetVisible(false);
        m_Settings.SetVisible(false);
        m_Credits.SetVisible(false);
        m_pNewsBrowser->SetVisible(false);

        if (GetIsIngame() && pQuestionBox->IsVisible())
        {
            pQuestionBox->Reset();
            pQuestionBox->Hide();
        }
        //        m_bIsInSubWindow = false;
    }
    else
        m_bFrameDelay = bFrameDelay;

    m_bHideGame = !bOverlay;
}

bool CMainMenu::IsVisible()
{
    return m_bIsVisible;
}

void CMainMenu::SetIsIngame(bool bIsIngame)
{
    // Save some performance by making sure we don't do all this if the new state == old
    if (m_bIsIngame != bIsIngame)
    {
        m_bIsIngame = bIsIngame;
        m_Settings.SetIsModLoaded(bIsIngame);

        // Reset frame rate limit
        CCore::GetSingleton().RecalculateFrameRateLimit(-1, false);
    }
}

bool CMainMenu::GetIsIngame()
{
    return m_bIsIngame;
}

bool CMainMenu::OnQuickConnectButtonClick(CGUIElement* pElement, bool left)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    if (left)
    {
        if (!g_pCore->IsNetworkReady())
        {
            ShowNetworkNotReadyWindow();
            return true;
        }

        g_pCore->GetCommands()->Execute("reconnect", "");
    }
    else
    {
        m_ServerBrowser.SetVisible(true);
        m_ServerBrowser.OnQuickConnectButtonClick();
    }

    return true;
}

bool CMainMenu::OnResumeButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    SetVisible(false);
    return true;
}

bool CMainMenu::OnBrowseServersButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    //    if ( !m_bIsInSubWindow )
    {
        m_ServerBrowser.SetVisible(true);
        //        m_bIsInSubWindow = true;
    }

    return true;
}

void CMainMenu::HideServerInfo()
{
    m_ServerInfo.Hide();
}

bool CMainMenu::OnDisconnectButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Send "disconnect" command to the command handler
    CCommands::GetSingleton().Execute("disconnect", "");

    return true;
}

bool CMainMenu::OnHostGameButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Load deathmatch, but with local play
    CModManager::GetSingleton().RequestLoad("local");

    return true;
}

bool CMainMenu::OnEditorButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Load deathmatch, but with local play
    CModManager::GetSingleton().RequestLoad("editor");

    return true;
}

bool CMainMenu::OnSettingsButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    //    if ( !m_bIsInSubWindow )
    {
        m_Settings.SetVisible(true);

        // Jax: not sure why this was commented, need it here if our main-menu is set to AlwaysOnTop
        //        m_bIsInSubWindow = true;
    }

    return true;
}

bool CMainMenu::OnAboutButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Determine if we're ingame or if the background is set to static
    // If so, show the old credits dialog
    m_Credits.SetVisible(true);

    return true;
}

bool CMainMenu::OnQuitButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Send "exit" command to the command handler
    CCommands::GetSingleton().Execute("exit", "");

    return true;
}

void CMainMenu::ReloadNews()
{
    delete m_pNewsBrowser;
    m_pNewsBrowser = new CNewsBrowser();
    m_pNewsBrowser->CreateHeadlines();
    m_pNewsBrowser->SetVisible(true);
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::AskUserIfHeWantsToDisconnect
//
// Ask user if he wants to disconnect
//
/////////////////////////////////////////////////////////////
void CMainMenu::AskUserIfHeWantsToDisconnect(uchar menuType)
{
    SStringX strMessage(
        _("This will disconnect you from the current server."
          "\n\nAre you sure you want to disconnect?"));
    CQuestionBox* pQuestionBox = CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow();
    pQuestionBox->Reset();
    pQuestionBox->SetTitle(_("DISCONNECT WARNING"));
    pQuestionBox->SetMessage(strMessage);
    pQuestionBox->SetButton(0, _("No"));
    pQuestionBox->SetButton(1, _("Yes"));
    pQuestionBox->SetCallback(StaticWantsToDisconnectCallBack, (void*)menuType);
    pQuestionBox->Show();
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::ShowNetworkNotReadyWindow
//
// Shows a window with information that the network module is not ready.
//
/////////////////////////////////////////////////////////////
void CMainMenu::ShowNetworkNotReadyWindow()
{
    static auto HideQuestionWindow = [](void* window, uint) { reinterpret_cast<CQuestionBox*>(window)->Hide(); };

    CQuestionBox& window = m_QuestionBox;
    window.Reset();
    window.SetTitle(_("INFORMATION"));
    window.SetMessage("\n\nThe network module is not ready.\nPlease wait a moment and try again.");
    window.SetButton(0, _("OK"));
    window.SetCallback(HideQuestionWindow, &window);
    window.Show();
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::StaticWantsToDisconnectCallBack
//
// Callback from disconnect question
//
/////////////////////////////////////////////////////////////
void CMainMenu::StaticWantsToDisconnectCallBack(void* pData, uint uiButton)
{
    CLocalGUI::GetSingleton().GetMainMenu()->WantsToDisconnectCallBack(pData, uiButton);
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::WantsToDisconnectCallBack
//
// Callback from disconnect question.
// If user says it's ok, continue with menu item selection
//
/////////////////////////////////////////////////////////////
void CMainMenu::WantsToDisconnectCallBack(void* pData, uint uiButton)
{
    CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow()->Reset();

    if (uiButton == 1)
    {
        int menuType = (int)pData;
        switch (menuType)
        {
            case MENU_ITEM_HOST_GAME:
                OnHostGameButtonClick();
                break;
            case MENU_ITEM_MAP_EDITOR:
                OnEditorButtonClick();
                break;
            case MENU_ITEM_DISCONNECT:
                OnDisconnectButtonClick();
                break;
            default:
                break;
        }
    }
}

static SString CmlJson(const SString& s)
{
    SString out = "\"";
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += static_cast<char>(c);
        }
        else if (c < 0x20)
            out += ' ';
        else
            out += static_cast<char>(c);
    }
    return out + "\"";
}

void CMainMenu::CmlDrawBoot()
{
    if (m_bCmlBootDone)
        return;
    const unsigned long ulNow = GetTickCount32();
    if (!m_ulCmlBootStart)
        m_ulCmlBootStart = ulNow;
    if (m_pCml && (m_pCml->IsActive() || m_pCml->IsFailed()) && !m_ulCmlBootUntil)
        m_ulCmlBootUntil = ulNow + 300;
    if (m_bIsIngame || (m_ulCmlBootUntil && ulNow >= m_ulCmlBootUntil) || ulNow - m_ulCmlBootStart > 20000)
    {
        m_bCmlBootDone = true;
        if (m_pCmlBootTex)
        {
            m_pCmlBootTex->Release();
            m_pCmlBootTex = nullptr;
        }
        return;
    }
    m_pGraphics->DrawRectangle(0, 0, m_ScreenSize.fX, m_ScreenSize.fY, 0xFF0E0F11);
    if (!m_pCmlBootTex)
        m_pCmlBootTex = m_pGraphics->GetRenderItemManager()->CreateTexture(CalcMTASAPath("MTA\\cgui\\images\\cm_boot.png"), nullptr, false);
    if (m_pCmlBootTex && m_pCmlBootTex->m_uiSizeX && m_pCmlBootTex->m_uiSizeY)
    {
        const float fH = m_ScreenSize.fY * 0.3f;
        const float fW = fH * m_pCmlBootTex->m_uiSizeX / m_pCmlBootTex->m_uiSizeY;
        m_pGraphics->DrawTexture(m_pCmlBootTex, (m_ScreenSize.fX - fW) * 0.5f, (m_ScreenSize.fY - fH) * 0.5f, fW / m_pCmlBootTex->m_uiSizeX,
                                 fH / m_pCmlBootTex->m_uiSizeY);
    }
}

static bool CmlValidAddress(const SString& strAddr)
{
    SString strHost, strPort;
    if (strAddr.length() > 21 || !strAddr.Split(":", &strHost, &strPort) || strHost.empty() || strPort.empty() || strHost.length() > 15 ||
        strPort.length() > 5)
        return false;
    int iDots = 0;
    for (char c : strHost)
    {
        if (c == '.')
            iDots++;
        else if (!isdigit(static_cast<unsigned char>(c)))
            return false;
    }
    for (char c : strPort)
        if (!isdigit(static_cast<unsigned char>(c)))
            return false;
    const int iPort = atoi(strPort);
    return iDots == 3 && iPort > 0 && iPort <= 65535;
}

static SString CmlCleanName(const SString& strName)
{
    SString out;
    for (unsigned char c : strName)
    {
        if (c < 0x20 || c == 0x7F)
            continue;
        out += static_cast<char>(c);
        if (out.length() >= 80)
            break;
    }
    return out;
}

static std::vector<std::vector<SString>> CmlReadList(const char* szVar, size_t uiFields, size_t uiMax)
{
    SString strRaw;
    CVARS_GET(szVar, strRaw);
    std::vector<SString> lines;
    strRaw.Split("\n", lines);
    std::vector<std::vector<SString>> out;
    for (const SString& line : lines)
    {
        std::vector<SString> f;
        line.Split("\t", f);
        if (f.size() != uiFields || !CmlValidAddress(f[0]))
            continue;
        out.push_back(f);
        if (out.size() >= uiMax)
            break;
    }
    return out;
}

static unsigned int s_uiCmlListGen = 0;

static void CmlWriteList(const char* szVar, const std::vector<std::vector<SString>>& list)
{
    s_uiCmlListGen++;
    SString strRaw;
    for (const auto& f : list)
    {
        if (!strRaw.empty())
            strRaw += "\n";
        for (size_t i = 0; i < f.size(); i++)
            strRaw += (i ? "\t" : "") + f[i];
    }
    CVARS_SET(szVar, strRaw);
    CCore::GetSingleton().SaveConfig();
}

static SString CmlIdForConnUncached(const SString& strConn);

static SString CmlIdForConn(const SString& strConn)
{
    static SString      s_strConn, s_strId;
    static unsigned int s_uiGen = ~0u;
    if (strConn != s_strConn || s_uiGen != s_uiCmlListGen)
    {
        s_strConn = strConn;
        s_uiGen = s_uiCmlListGen;
        s_strId = CmlIdForConnUncached(strConn);
    }
    return s_strId;
}

static SString CmlIdForConnUncached(const SString& strConn)
{
    if (!CmlValidAddress(strConn))
        return strConn;
    for (const auto& f : CmlReadList("cml_recent", 4, 12))
        if (f[3] == strConn && f[0] != strConn)
            return f[0];
    const size_t uiSep = strConn.rfind(':');
    if (uiSep == std::string::npos)
        return strConn;
    const SString strIp = strConn.substr(0, uiSep);
    const SString strPort = strConn.substr(uiSep + 1);
    for (const auto& f : CmlReadList("cml_manual", 2, 20))
        if (f[1] == strPort && f[0].substr(0, f[0].rfind(':')) == strIp && f[0] != strConn)
            return f[0];
    return strConn;
}

SString CMainMenu::CmlListsJson()
{
    if (!m_bCmlListsDirty)
        return m_strCmlLists;
    m_bCmlListsDirty = false;
    SString strFavs, strRecent;
    for (const auto& f : CmlReadList("cml_favs", 2, 50))
        strFavs += SString("%s[%s,%s]", strFavs.empty() ? "" : ",", *CmlJson(f[0]), *CmlJson(f[1]));
    for (const auto& f : CmlReadList("cml_recent", 4, 12))
    {
        const SString strConn = CmlValidAddress(f[3]) ? f[3] : f[0];
        strRecent += SString("%s[%s,%s,%u,%s]", strRecent.empty() ? "" : ",", *CmlJson(f[0]), *CmlJson(f[1]), static_cast<uint>(atoi(f[2])), *CmlJson(strConn));
    }
    SString strManual;
    for (const auto& f : CmlReadList("cml_manual", 2, 20))
    {
        const int iPort = atoi(f[1]);
        if (iPort > 0 && iPort <= 65535)
            strManual += SString("%s[%s,%d]", strManual.empty() ? "" : ",", *CmlJson(f[0]), iPort);
    }
    SString strLocal;
    for (const auto& f : CmlReadList("cml_favs_local", 1, 50))
        strLocal += SString("%s%s", strLocal.empty() ? "" : ",", *CmlJson(f[0]));
    CmlPlayLoad();
    SString strTime;
    for (const auto& item : g_CmlPlay)
        if (item.second >= 60)
            strTime += SString("%s%s:%u", strTime.empty() ? "" : ",", *CmlJson(item.first), item.second);
    m_strCmlLists = SString("\"favs\":[%s],\"recent\":[%s],\"manual\":[%s],\"favLocal\":[%s],\"time\":{%s}", *strFavs, *strRecent, *strManual, *strLocal, *strTime);
    return m_strCmlLists;
}

void CMainMenu::CmlAddRecent(const SString& strId, const SString& strName, const SString& strConn)
{
    auto list = CmlReadList("cml_recent", 4, 12);
    SString strKeepName = strName;
    for (auto it = list.begin(); it != list.end();)
    {
        if ((*it)[0] == strId || (strConn != strId && (*it)[0] == strConn))
        {
            if (strKeepName.empty() && (*it)[0] == strId)
                strKeepName = (*it)[1];
            it = list.erase(it);
        }
        else
            ++it;
    }
    list.insert(list.begin(), {strId, CmlCleanName(strKeepName), SString("%u", static_cast<uint>(time(nullptr))), strConn});
    if (list.size() > 12)
        list.resize(12);
    CmlWriteList("cml_recent", list);
    m_bCmlListsDirty = true;
    CCmlAccount::ServerOp("recent", strId, CmlCleanName(strKeepName), true, strConn, 0);
}

void CMainMenu::CmlToggleFav(const SString& strId, const SString& strName)
{
    auto list = CmlReadList("cml_favs", 2, 50);
    bool bRemoved = false;
    for (auto it = list.begin(); it != list.end();)
    {
        if ((*it)[0] == strId)
        {
            it = list.erase(it);
            bRemoved = true;
        }
        else
            ++it;
    }
    if (!bRemoved)
    {
        if (list.size() >= 50)
            list.pop_back();
        list.insert(list.begin(), {strId, CmlCleanName(strName)});
    }
    CmlWriteList("cml_favs", list);
    auto local = CmlReadList("cml_favs_local", 1, 50);
    for (auto it = local.begin(); it != local.end();)
        it = (*it)[0] == strId ? local.erase(it) : it + 1;
    if (!bRemoved)
        local.insert(local.begin(), {strId});
    if (local.size() > 50)
        local.resize(50);
    CmlWriteList("cml_favs_local", local);
    m_bCmlListsDirty = true;
    CCmlAccount::ServerOp("fav", strId, CmlCleanName(strName), !bRemoved, SString(), 0);
}

void CMainMenu::CmlSetLists(const SString& strRaw)
{
    std::vector<SString> lines;
    strRaw.Split("\n", lines);
    std::vector<std::vector<SString>> favs, recent;
    for (const SString& line : lines)
    {
        std::vector<SString> f;
        line.Split("\t", f);
        if (f.size() == 3 && f[0] == "F" && CmlValidAddress(f[1]) && favs.size() < 50)
            favs.push_back({f[1], CmlCleanName(f[2])});
        else if (f.size() == 5 && f[0] == "R" && CmlValidAddress(f[1]) && recent.size() < 12)
            recent.push_back({f[1], CmlCleanName(f[2]), SString("%u", static_cast<uint>(strtoul(f[3], nullptr, 10))), CmlValidAddress(f[4]) ? f[4] : f[1]});
    }
    CmlWriteList("cml_favs", favs);
    CmlWriteList("cml_recent", recent);
    m_bCmlListsDirty = true;
}

SString CMainMenu::CmlState()
{
    SString strHost;
    int     iPort = 0;
    CVARS_GET("host", strHost);
    CVARS_GET("port", iPort);
    if (strHost == "localhost")
        strHost = "127.0.0.1";
    const SString strConnAddress = strHost.empty() ? SString() : SString("%s:%d", *strHost, iPort);
    const SString strAddress = CmlIdForConn(strConnAddress);
    CCmlAccount::SetServerId(m_bIsIngame ? strAddress : SString());
    SString       strName = strAddress;
    if (strHost == "127.0.0.1")
        strName = "Lokalny serwer testowy";

    if (m_bIsIngame && CmlValidAddress(strConnAddress) && strConnAddress != m_strCmlRecorded)
    {
        m_strCmlRecorded = strConnAddress;
        if (strConnAddress == m_strCmlPendingConn && CmlValidAddress(m_strCmlPendingId))
            CmlAddRecent(m_strCmlPendingId, m_strCmlPendingName, strConnAddress);
        else
            CmlAddRecent(strAddress, "", strConnAddress);
        m_strCmlPendingConn.clear();
    }
    else if (!m_bIsIngame)
        m_strCmlRecorded.clear();

    SString strNick;
    CVARS_GET("nick", strNick);
    const float fSfx = Clamp(0.0f, CVARS_GET_VALUE<float>("cml_menu_sfx") * CVARS_GET_VALUE<float>("mastervolume"), 1.0f);
    SString     strVersion = "MTA " MTA_DM_VERSIONSTRING;
    SString     strFilter;
    CVARS_GET("cml_list_filter", strFilter);
    const size_t uiTab = strFilter.find('|');
    const SString strFilterFlags = uiTab == std::string::npos ? strFilter : strFilter.substr(0, uiTab);
    const SString strFilterQ = uiTab == std::string::npos ? SString() : strFilter.substr(uiTab + 1);
    return SString("{\"connected\":%s,\"server\":%s,\"address\":%s,\"last\":%s,\"lastAddress\":%s,\"version\":%s,\"nick\":%s,\"sfx\":%d,\"filterFlags\":%s,\"filterQ\":%s,%s,%s}",
                   m_bIsIngame ? "true" : "false", *CmlJson(m_bIsIngame ? strName : SString()), *CmlJson(m_bIsIngame ? strAddress : SString()),
                   *CmlJson(m_bIsIngame ? SString() : strName), *CmlJson(m_bIsIngame ? SString() : strAddress), *CmlJson(strVersion),
                   *CmlJson(CmlCleanName(strNick).Left(22)), static_cast<int>(fSfx * 100.0f + 0.5f), *CmlJson(strFilterFlags), *CmlJson(strFilterQ), *CmlListsJson(), *CCmlAccount::StateJson());
}

void CMainMenu::CmlAction(const SString& strAction, const SString& strArg)
{
    WatchDogUserDidInteractWithMenu();
    if (strAction == "console")
    {
        CLocalGUI::GetSingleton().SetConsoleVisible(!CLocalGUI::GetSingleton().IsConsoleVisible());
        return;
    }

    if (strAction == "list_filter")
    {
        const size_t uiSep = strArg.find('\t');
        if (uiSep == std::string::npos || uiSep > 3 || strArg.length() > 260)
            return;
        SString strFlags;
        for (char c : strArg.substr(0, uiSep))
            if ((c == 'f' || c == 'o' || c == 'p') && strFlags.find(c) == std::string::npos)
                strFlags += c;
        SString strQ;
        for (unsigned char c : strArg.substr(uiSep + 1))
            if (c >= 0x20 && c != 0x7F)
                strQ += static_cast<char>(c);
        const SString strNew = strFlags + "|" + strQ;
        SString       strOld;
        CVARS_GET("cml_list_filter", strOld);
        if (strNew != strOld)
        {
            CVARS_SET("cml_list_filter", strNew);
            CCore::GetSingleton().SaveConfig();
        }
        return;
    }

    if (m_ucFade != FADE_VISIBLE)
        return;

    if (strAction == "fav")
    {
        std::vector<SString> f;
        strArg.Split("\t", f);
        if (f.size() == 2 && CmlValidAddress(f[0]))
            CmlToggleFav(f[0], f[1]);
        return;
    }

    if (strAction == "lists_set")
    {
        CmlSetLists(strArg);
        return;
    }

    if (strAction == "recent_fix")
    {
        std::vector<SString> f;
        strArg.Split("	", f);
        if (f.size() != 2 || !CmlValidAddress(f[0]) || !CmlValidAddress(f[1]) || f[0] == f[1])
            return;
        if (f[0].substr(0, f[0].rfind(':')) != f[1].substr(0, f[1].rfind(':')))
            return;
        auto list = CmlReadList("cml_recent", 4, 12);
        bool bPolluted = false;
        for (const auto& r : list)
            if (r[0] == f[1] && r[3] == f[1])
                bPolluted = true;
        if (!bPolluted)
            return;
        std::vector<std::vector<SString>> out;
        int                               iAt = -1;
        for (const auto& r : list)
        {
            if (r[0] != f[0] && !(r[0] == f[1] && r[3] == f[1]))
            {
                out.push_back(r);
                continue;
            }
            if (iAt < 0)
            {
                iAt = static_cast<int>(out.size());
                out.push_back({f[0], r[1], r[2], f[1]});
            }
            else if (out[iAt][1].empty())
                out[iAt][1] = r[1];
        }
        CmlWriteList("cml_recent", out);
        m_bCmlListsDirty = true;
        CCmlAccount::ServerOp("recent", f[0], out[iAt][1], true, f[1], static_cast<unsigned int>(strtoul(out[iAt][2], nullptr, 10)));
        return;
    }

    if (strAction == "manual_set" || strAction == "manual_del")
    {
        std::vector<SString> f;
        strArg.Split("\t", f);
        if (f.empty() || !CmlValidAddress(f[0]))
            return;
        auto list = CmlReadList("cml_manual", 2, 20);
        for (auto it = list.begin(); it != list.end();)
            it = (*it)[0] == f[0] ? list.erase(it) : it + 1;
        if (strAction == "manual_set")
        {
            const int iPort = f.size() == 2 ? atoi(f[1]) : 0;
            if (iPort < 1 || iPort > 65535)
                return;
            list.insert(list.begin(), {f[0], SString("%d", iPort)});
            if (list.size() > 20)
                list.resize(20);
        }
        CmlWriteList("cml_manual", list);
        m_bCmlListsDirty = true;
        return;
    }

    if (strAction == "connect")
    {
        std::vector<SString> f;
        strArg.Split("\t", f);
        if (f.empty() || !CmlValidAddress(f[0]))
            return;
        SString strHost, strPort;
        f[0].Split(":", &strHost, &strPort);
        if (!g_pCore->IsNetworkReady())
        {
            ShowNetworkNotReadyWindow();
            return;
        }
        m_strCmlPendingConn = f[0];
        m_strCmlPendingId = f.size() >= 2 && CmlValidAddress(f[1]) ? f[1] : f[0];
        m_strCmlPendingName = f.size() >= 3 ? CmlCleanName(f[2]) : SString();
        CCommands::GetSingleton().Execute("connect", SString("%s %s", *strHost, *strPort));
        return;
    }

    if (strAction == "resume")
        OnResumeButtonClick(nullptr);
    else if (strAction == "reconnect" && !m_bIsIngame)
        OnQuickConnectButtonClick(nullptr, true);
    else if (strAction == "browse")
        OnBrowseServersButtonClick(nullptr);
    else if (strAction == "settings")
        OnSettingsButtonClick(nullptr);
    else if (strAction == "about")
        OnAboutButtonClick(nullptr);
    else if (strAction == "quit")
        OnQuitButtonClick(nullptr);
    else if (strAction == "disconnect" && m_bIsIngame)
        OnDisconnectButtonClick();
}
