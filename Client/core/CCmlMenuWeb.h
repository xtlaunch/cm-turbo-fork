#pragma once

#include <core/CWebViewInterface.h>
#include <core/CWebBrowserEventsInterface.h>

class CMainMenu;
class CGUIWebBrowser;
class CWebBrowserItem;
struct SHttpDownloadResult;
struct SCmlProbe;

class CCmlMenuWeb : public CWebBrowserEventsInterface
{
public:
    explicit CCmlMenuWeb(CMainMenu* pMenu);
    ~CCmlMenuWeb();

    void Pulse(bool bMenuVisible, float fAlpha, const SString& strState);
    bool IsActive() const { return m_pView != nullptr && m_bReady; }
    bool IsFailed() const { return m_bFailed; }
    void FetchServers(bool bLiveOnly);

    static void OnConsoleText(const char* szText);
    static void OnChatText(const char* szText, bool bColorCoded);
    static bool SystemCursor() { return ms_pInstance && ms_pInstance->m_bSysCursor; }
    static bool SystemCursorVisible();
    static void ApplyCursor();
    static void OnSideButton(int iButton);
    static void PushBench();
    static bool WantsKeyboard() { return ms_pInstance && ms_pInstance->m_bShown && ms_pInstance->m_bReady && ms_pInstance->m_bInteractive; }
    static bool WantsMouse() { return ms_pInstance && ms_pInstance->m_bNick && ms_pInstance->m_bShown && ms_pInstance->m_bReady && ms_pInstance->m_pView; }
    static bool ShowDialog(const SString& strTitle, const SString& strText, unsigned int uiFlags, GUI_CALLBACK* pHandler);
    static bool ShowRichPresenceConsent();
    void        MarkFailed();
    static void HideDialog();
    static bool SetTransfer(bool bVisible, uint64_t uiDone, uint64_t uiTotal);
    static bool RequestNick();
    static bool ShowPassword(const SString& strHost, unsigned short usPort, bool bWrong);
    static void HidePassword();

    void Events_OnCreated() override;
    void Events_OnLoadingStart(const SString& strURL, bool bMainFrame) override {}
    void Events_OnDocumentReady(const SString& strURL) override {}
    void Events_OnLoadingFailed(const SString& strURL, int errorCode, const SString& errorDescription) override;
    void Events_OnNavigate(const SString& strURL, bool bIsBlocked, bool bIsMainFrame) override {}
    void Events_OnPopup(const SString& strTargetURL, const SString& strOpenerURL) override {}
    void Events_OnChangeCursor(unsigned char ucCursor) override { m_ucCursor = ucCursor; }
    void Events_OnTriggerEvent(const SString& strEventName, const std::vector<std::string>& arguments) override;
    void Events_OnTooltip(const SString& strTooltip) override {}
    void Events_OnInputFocusChanged(bool bGainedFocus) override {}
    bool Events_OnResourcePathCheck(SString& strURL) override;
    bool Events_OnResourceFileCheck(const SString& strURL, CBuffer& outFileData) override;
    void Events_OnResourceBlocked(const SString& strURL, const SString& strDomain, unsigned char reason) override { WriteDebugEvent(SString("CCmlMenuWeb: zablokowano %s (%d)", *strURL, reason)); }
    void Events_OnAjaxRequest(CAjaxResourceHandlerInterface* pHandler, const SString& strURL) override {}
    void Events_OnConsoleMessage(const std::string& message, const std::string& source, int line, std::int16_t level) override {}

private:
    bool    TryCreate();
    void    Destroy();
    SString BaseDir() const;
    void    Run(const SString& strCode);
    void    PulseConsole(bool bShown);
    void    PulseProbe();
    void    StartProbe(const SString& strList, bool bOne);
    void    StopProbe();
    void    SendOverlays();
    bool    HasOverlay() const { return m_bDialog || m_bTransfer || m_bNick || m_bPw; }

    static SString JsString(const SString& str);
    static void    StaticListDone(const SHttpDownloadResult& result);
    static void    StaticLiveDone(const SHttpDownloadResult& result);
    static void    StaticLogosDone(const SHttpDownloadResult& result);

    static CCmlMenuWeb* ms_pInstance;

    CMainMenu*          m_pMenu = nullptr;
    CWebBrowserItem*    m_pItem = nullptr;
    CWebViewInterface*  m_pView = nullptr;
    CGUIWebBrowser*     m_pElement = nullptr;
    bool                m_bReady = false;
    bool                m_bFailed = false;
    bool                m_bShown = false;
    bool                m_bSysCursor = false;
    bool                m_bDlgConsent = false;
    unsigned char       m_ucCursor = 0;
    bool                m_bConsoleWasOpen = false;
    unsigned long       m_ulPauseAt = 0;
    unsigned long       m_ulNextStats = 0;
    SString             m_strSentStats;
    unsigned int        m_uiAttempts = 0;
    unsigned long       m_ulNextAttempt = 0;
    SString             m_strSentState;

    std::vector<SString> m_PendingLines;
    std::vector<SString> m_PendingChat;
    SString              m_strSentConsole;
    unsigned int         m_uiSentHistory = 0;
    bool                 m_bListPending = false;
    bool                 m_bLivePending = false;
    bool                 m_bLogosPending = false;
    bool                 m_bInteractive = false;
    bool                 m_bDialog = false;
    SString              m_strDialog;
    SString              m_strDlgTitle;
    SString              m_strDlgText;
    unsigned int         m_uiDlgFlags = 0;
    GUI_CALLBACK*        m_pDialogHandler = nullptr;
    unsigned int         m_uiDialogGen = 0;
    bool                 m_bTransfer = false;
    SString              m_strTransfer;
    SString              m_strTransferSent;
    bool                 m_bNick = false;
    bool                 m_bPw = false;
    SString              m_strPwHost;
    unsigned short       m_usPwPort = 0;
    SString              m_strPw;
    std::shared_ptr<SCmlProbe> m_pProbe;
    std::shared_ptr<SCmlProbe> m_pProbeOne;
    SString              m_strProbeOne;
    unsigned long        m_ulProbeAt = 0;
};
