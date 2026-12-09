#pragma once

struct SHttpDownloadResult;

class CCmlAccount
{
public:
    static void    PulseStats();
    static void    Pulse(bool bMenuVisible);
    static SString StateJson();
    static void    Refresh();
    static void    Login();
    static void    ServerOp(const char* szOp, const SString& strServer, const SString& strName, bool bOn, const SString& strConn, unsigned int uiTime, bool bRefresh = true);
    static void    RequestAvatar(const SString& strPath);
    static void    SetSyncUid(const SString& strUid);
    static void    SetServerId(const SString& strId);
    static bool    TakeOverview(SString& strOut);
    static bool    TakeAvatar(SString& strPath, SString& strData);
    static bool    ValidAddress(const SString& strAddr);
    static bool    PrepareJoin(const SString& strAddr);
    static bool    JoinPending();
    static void    CancelJoin();
    static const SString& JoinTicket();
    static SString TurboVersion();
    static void    WipeSecrets();

private:
    static void ReadSession();
    static void FetchOverview();
    static void StaticOverviewDone(const SHttpDownloadResult& result);
    static void StaticOpDone(const SHttpDownloadResult& result);
    static void StaticAvatarDone(const SHttpDownloadResult& result);
    static void StaticJoinDone(const SHttpDownloadResult& result);
};
