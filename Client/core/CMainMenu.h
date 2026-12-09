/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMainMenu.h
 *  PURPOSE:     Header file for main menu graphical user interface class
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

class CMainMenu;

#pragma once

#include "CCore.h"
#include "CQuestionBox.h"
#include <ServerBrowser/CServerBrowser.h>
#include <ServerBrowser/CServerInfo.h>
#include "CSettings.h"
#include "CCredits.h"
#include <Graphics/CGraphics.h>
class CNewsBrowser;

class CMainMenu
{
    friend class CServerBrowser;
    friend class CSettings;
    friend class CCredits;

public:
    CMainMenu(CGUI* pManager);
    ~CMainMenu();

    void Update();

    void Show(bool bOverlay);
    void Hide();

    void SetVisible(bool bVisible, bool bOverlay = true, bool bFrameDelay = true);
    bool IsVisible();
    bool IsFading() { return m_ucFade == FADE_IN || m_ucFade == FADE_OUT; }

    void SetIsIngame(bool bIsIngame);
    bool GetIsIngame();

    CServerBrowser* GetServerBrowser() { return &m_ServerBrowser; };
    CSettings*      GetSettingsWindow() { return &m_Settings; };
    CQuestionBox*   GetQuestionWindow() { return &m_QuestionBox; };
    CNewsBrowser*   GetNewsBrowser() { return m_pNewsBrowser; };

    bool HasStarted() { return m_bStarted; };

    void ReloadNews();
    void OnEscapePressedOffLine();

    static void StaticWantsToDisconnectCallBack(void* pData, uint uiButton);
    void        WantsToDisconnectCallBack(void* pData, uint uiButton);
    void        AskUserIfHeWantsToDisconnect(uchar menuType);

    void ShowNetworkNotReadyWindow();

    void CmlAction(const SString& strAction, const SString& strArg);

private:
    bool OnQuickConnectButtonClick(CGUIElement* pElement, bool left);
    bool OnResumeButtonClick(CGUIElement* pElement);
    bool OnBrowseServersButtonClick(CGUIElement* pElement);
    bool OnHostGameButtonClick();
    bool OnDisconnectButtonClick();
    bool OnEditorButtonClick();
    bool OnSettingsButtonClick(CGUIElement* pElement);
    bool OnAboutButtonClick(CGUIElement* pElement);
    bool OnQuitButtonClick(CGUIElement* pElement);

    void HideServerInfo();

    CGUI* m_pManager;

    // Submenu classes
    CQuestionBox       m_QuestionBox;
    CSettings          m_Settings;
    CNewsBrowser*      m_pNewsBrowser;
    CCredits           m_Credits;
    CServerBrowser     m_ServerBrowser;
    CServerInfo        m_ServerInfo;

    // Properties
    bool m_bIsIngame;
    bool m_bIsVisible;
    bool m_bIsFullyVisible;
    bool m_bFrameDelay{false};
    bool m_bIsInSubWindow;
    bool m_bHideGame{false};

    CGraphics* m_pGraphics;
    bool       m_bStarted{false};
    CVector2D  m_ScreenSize;

    // Fade variables
    unsigned char m_ucFade;
    float         m_fFader;
    bool          m_bCursorAlphaReset;

    class CCmlMenuWeb*               m_pCml = nullptr;
    SString                          CmlState();
    SString                          CmlListsJson();
    void                             CmlAddRecent(const SString& strId, const SString& strName, const SString& strConn);
    void                             CmlPlayPulse();
    void                             CmlToggleFav(const SString& strId, const SString& strName);
    void                             CmlSetLists(const SString& strRaw);
    SString                          m_strCmlPendingConn;
    SString                          m_strCmlPendingId;
    SString                          m_strCmlPendingName;
    SString                          m_strCmlRecorded;
    SString                          m_strCmlLists;
    bool                             m_bCmlListsDirty = true;
    void                             CmlDrawBoot();
    class CTextureItem*              m_pCmlBootTex = nullptr;
    unsigned long                    m_ulCmlBootStart = 0;
    unsigned long                    m_ulCmlBootUntil = 0;
    bool                             m_bCmlBootDone = false;

    // Fade states
    enum eFadeStates
    {
        FADE_VISIBLE,
        FADE_INVISIBLE,
        FADE_IN,
        FADE_OUT
    };

    // Main menu items
    enum eMenuItems
    {
        MENU_ITEM_DISCONNECT,
        MENU_ITEM_QUICK_CONNECT,
        MENU_ITEM_BROWSE_SERVERS,
        MENU_ITEM_HOST_GAME,
        MENU_ITEM_MAP_EDITOR,
        MENU_ITEM_SETTINGS,
        MENU_ITEM_ABOUT,
        MENU_ITEM_QUIT,
    };
};
