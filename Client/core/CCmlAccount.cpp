#include "StdInc.h"
#include "CCmlAccount.h"
#include <deque>

namespace
{
    const char*         CML_API = "https://cmlauncher.pl";
    const char*         CML_SESSION_FILE = "cml-launcher.json";
    const char*         CML_VERSION_FILE = "cml-version.txt";
    const char*         CML_STATS_FILE = "cml-stats.json";
    const unsigned long CML_STATS_EVERY = 20000;
    const unsigned long CML_SESSION_EVERY = 5000;
    const unsigned long CML_OVERVIEW_EVERY = 30000;
    const unsigned long CML_OVERVIEW_MIN = 4000;
    const size_t        CML_MAX_AVATARS = 300;
    const size_t        CML_MAX_JOIN_TICKET = 512;
    const size_t        CML_MAX_AVATAR_BYTES = 200 * 1024;

    SString       ms_strTicket;
    SString       ms_strRejected;
    long long     ms_llTicketExp = 0;
    SString       ms_strCustom;
    SString       ms_strLatest;
    bool          ms_bVersionRead = false;
    unsigned long ms_ulNextSession = 0;
    unsigned long ms_ulNextOverview = 0;
    unsigned long ms_ulLastOverview = 0;
    bool          ms_bOverviewPending = false;
    bool          ms_bWantOverview = false;
    bool          ms_bWasVisible = false;
    bool          ms_bHadTicket = false;
    int           ms_iPending = 0;
    SString       ms_strOverview;
    bool          ms_bOverviewReady = false;
    SString       ms_strState;
    bool          ms_bStateDirty = true;
    unsigned long ms_ulStatsSample = 0;
    unsigned long ms_ulStatsWrite = 0;
    double        ms_dFpsSum = 0;
    int           ms_iFpsCount = 0;
    bool          ms_bStatsInGame = false;
    SString       ms_strServerId;
    SString       ms_strJoinTicket;
    uintptr_t     ms_uiJoinSeq = 0;
    bool          ms_bJoinPending = false;

    std::deque<std::pair<SString, SString>> ms_Avatars;
    std::set<SString>                       ms_AvatarAsked;

    struct SAvatarJob
    {
        SString strPath;
    };

    CNetHTTPDownloadManagerInterface* Http()
    {
        return g_pCore->GetNetwork() ? g_pCore->GetNetwork()->GetHTTPDownloadManager(EDownloadMode::CORE_ASE_LIST) : nullptr;
    }

    bool VersionOk(const SString& str)
    {
        if (str.empty() || str.length() > 17)
            return false;
        int iDots = 0;
        for (char c : str)
        {
            if (c == '.')
                iDots++;
            else if (!isdigit(static_cast<unsigned char>(c)))
                return false;
        }
        return iDots == 2 && str[0] != '.' && str[str.length() - 1] != '.' && !str.Contains("..");
    }

    bool VersionNewer(const SString& strA, const SString& strB)
    {
        unsigned int a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
        sscanf(strA, "%u.%u.%u", &a[0], &a[1], &a[2]);
        sscanf(strB, "%u.%u.%u", &b[0], &b[1], &b[2]);
        for (int i = 0; i < 3; i++)
        {
            if (a[i] != b[i])
                return a[i] > b[i];
        }
        return false;
    }

    SString JsonField(const SString& strJson, const char* szKey, bool bString)
    {
        const SString strNeedle = SString("\"%s\"", szKey);
        size_t        uiPos = strJson.find(strNeedle);
        if (uiPos == SString::npos)
            return SString();
        uiPos = strJson.find(':', uiPos + strNeedle.length());
        if (uiPos == SString::npos)
            return SString();
        uiPos++;
        while (uiPos < strJson.length() && (strJson[uiPos] == ' ' || strJson[uiPos] == '\t'))
            uiPos++;
        if (bString)
        {
            if (uiPos >= strJson.length() || strJson[uiPos] != '"')
                return SString();
            const size_t uiEnd = strJson.find('"', uiPos + 1);
            if (uiEnd == SString::npos || uiEnd - uiPos > 1200)
                return SString();
            const SString strValue = strJson.substr(uiPos + 1, uiEnd - uiPos - 1);
            return strValue.find('\\') == SString::npos ? strValue : SString();
        }
        size_t uiEnd = uiPos;
        while (uiEnd < strJson.length() && isdigit(static_cast<unsigned char>(strJson[uiEnd])) && uiEnd - uiPos < 15)
            uiEnd++;
        return strJson.substr(uiPos, uiEnd - uiPos);
    }

    bool TicketOk(const SString& str)
    {
        if (str.length() < 40 || str.length() > 1024)
            return false;
        for (unsigned char c : str)
        {
            if (!(isalnum(c) || c == '.' || c == '_' || c == '-'))
                return false;
        }
        return true;
    }

    bool AvatarPathOk(const SString& str)
    {
        if (str.length() == 34 && str.BeginsWith("/logo/") && str.EndsWith(".png"))
        {
            for (size_t i = 6; i < 30; i++)
                if (!(isdigit(static_cast<unsigned char>(str[i])) || (str[i] >= 'a' && str[i] <= 'f')))
                    return false;
            return true;
        }
        if (str.length() < 44 || str.length() > 64 || !str.BeginsWith("/avatar/") || !str.EndsWith(".png"))
            return false;
        int iSlashes = 0;
        for (size_t i = 8; i < str.length() - 4; i++)
        {
            const unsigned char c = str[i];
            if (c == '/')
                iSlashes++;
            else if (!(isdigit(c) || (c >= 'a' && c <= 'f') || c == '_'))
                return false;
        }
        return iSlashes == 1;
    }

    SString Json(const SString& s)
    {
        SString out = "\"";
        for (unsigned char c : s)
        {
            if (c == '"' || c == '\\')
            {
                out += '\\';
                out += static_cast<char>(c);
            }
            else if (c < 0x20 || c == 0x7F)
                out += ' ';
            else
                out += static_cast<char>(c);
        }
        return out + "\"";
    }

    SString Base64(const char* pData, size_t uiSize)
    {
        static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        SString            out;
        out.reserve((uiSize + 2) / 3 * 4);
        for (size_t i = 0; i < uiSize; i += 3)
        {
            const unsigned int a = static_cast<unsigned char>(pData[i]);
            const unsigned int b = i + 1 < uiSize ? static_cast<unsigned char>(pData[i + 1]) : 0;
            const unsigned int c = i + 2 < uiSize ? static_cast<unsigned char>(pData[i + 2]) : 0;
            const unsigned int v = (a << 16) | (b << 8) | c;
            out += T[(v >> 18) & 63];
            out += T[(v >> 12) & 63];
            out += i + 1 < uiSize ? T[(v >> 6) & 63] : '=';
            out += i + 2 < uiSize ? T[v & 63] : '=';
        }
        return out;
    }

    bool HasTicket()
    {
        return !ms_strTicket.empty() && static_cast<long long>(time(nullptr)) < ms_llTicketExp - 20;
    }

    SHttpRequestOptions Options()
    {
        SHttpRequestOptions options;
        options.uiConnectionAttempts = 1;
        options.uiConnectTimeoutMs = 8000;
        options.uiMaxRedirects = 0;
        options.requestHeaders["Authorization"] = "Bearer " + ms_strTicket;
        return options;
    }
}

void CCmlAccount::WipeSecrets()
{
    if (!ms_strTicket.empty())
        SecureZeroMemory(&ms_strTicket[0], ms_strTicket.size());
    if (!ms_strJoinTicket.empty())
        SecureZeroMemory(&ms_strJoinTicket[0], ms_strJoinTicket.size());
    ms_llTicketExp = 0;
}

SString CCmlAccount::TurboVersion()
{
    if (!ms_bVersionRead)
    {
        ms_bVersionRead = true;
        SString strVersion;
        if (FileLoad(CalcMTASAPath(CML_VERSION_FILE), strVersion, 64))
        {
            strVersion = strVersion.TrimEnd("\n").TrimEnd("\r").TrimEnd(" ");
            if (VersionOk(strVersion))
                ms_strCustom = strVersion;
        }
        ms_bStateDirty = true;
    }
    return ms_strCustom;
}

bool CCmlAccount::ValidAddress(const SString& strAddr)
{
    SString strHost, strPort;
    if (strAddr.length() > 21 || !strAddr.Split(":", &strHost, &strPort) || strHost.empty() || strPort.empty() || strHost.length() > 15 || strPort.length() > 5)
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
    {
        if (!isdigit(static_cast<unsigned char>(c)))
            return false;
    }
    const int iPort = atoi(strPort);
    return iDots == 3 && iPort > 0 && iPort <= 65535;
}

void CCmlAccount::ReadSession()
{
    if (!ms_bVersionRead)
    {
        ms_bVersionRead = true;
        SString strVersion;
        if (FileLoad(CalcMTASAPath(CML_VERSION_FILE), strVersion, 64))
        {
            strVersion = strVersion.TrimEnd("\n").TrimEnd("\r").TrimEnd(" ");
            if (VersionOk(strVersion))
                ms_strCustom = strVersion;
        }
        ms_bStateDirty = true;
    }

    SString strRaw, strTicket, strLatest;
    long long llExp = 0;
    if (FileLoad(CalcMTASAPath(CML_SESSION_FILE), strRaw, 4096) && !strRaw.empty() && strRaw[0] == '{')
    {
        strTicket = JsonField(strRaw, "ticket", true);
        strLatest = JsonField(strRaw, "latest", true);
        llExp = atoll(JsonField(strRaw, "exp", false));
    }
    if (!TicketOk(strTicket) || llExp <= static_cast<long long>(time(nullptr)) || strTicket == ms_strRejected)
    {
        strTicket.clear();
        llExp = 0;
    }
    if (!VersionOk(strLatest) || ms_strCustom.empty() || !VersionNewer(strLatest, ms_strCustom))
        strLatest.clear();

    if (strLatest != ms_strLatest)
    {
        ms_strLatest = strLatest;
        ms_bStateDirty = true;
    }
    if (strTicket != ms_strTicket)
    {
        const bool bHad = !ms_strTicket.empty();
        ms_strTicket = strTicket;
        ms_llTicketExp = llExp;
        if (bHad != !strTicket.empty())
            ms_bWantOverview = true;
    }
}

void CCmlAccount::PulseStats()
{
    const unsigned long ulNow = GetTickCount32();
    const bool          bInGame = CCore::GetSingleton().IsConnected();
    if (bInGame && ulNow - ms_ulStatsSample >= 1000)
    {
        ms_ulStatsSample = ulNow;
        const float fFps = g_pCore->GetGame() ? g_pCore->GetGame()->GetFPS() : 0.0f;
        if (fFps > 0.0f && fFps < 2000.0f)
        {
            ms_dFpsSum += fFps;
            ms_iFpsCount++;
        }
    }
    if (bInGame == ms_bStatsInGame && ulNow - ms_ulStatsWrite < CML_STATS_EVERY)
        return;
    ms_bStatsInGame = bInGame;
    ms_ulStatsWrite = ulNow;
    SString strServer, strNick;
    if (bInGame)
    {
        SString strHost;
        int     iPort = 0;
        CVARS_GET("host", strHost);
        CVARS_GET("port", iPort);
        if (strHost == "localhost")
            strHost = "127.0.0.1";
        const SString strAddr = SString("%s:%d", *strHost, iPort);
        if (ValidAddress(strAddr))
            strServer = strAddr;
        CVARS_GET("nick", strNick);
    }
    const int iFps = ms_iFpsCount ? static_cast<int>(ms_dFpsSum / ms_iFpsCount + 0.5) : 0;
    ms_dFpsSum = 0;
    ms_iFpsCount = 0;
    const SString strId = bInGame && ValidAddress(ms_strServerId) ? ms_strServerId : strServer;
    const SString strBody = SString("{\"at\":%lld,\"server\":%s,\"id\":%s,\"fps\":%d,\"nick\":%s}", static_cast<long long>(time(nullptr)), *Json(strServer), *Json(strId),
                                    iFps, *Json(strNick.Left(32)));
    const SString strPath = CalcMTASAPath(CML_STATS_FILE);
    const SString strTmp = strPath + ".tmp";
    if (FileSave(strTmp, strBody))
    {
        if (!MoveFileExW(FromUTF8(strTmp), FromUTF8(strPath), MOVEFILE_REPLACE_EXISTING))
            FileDelete(strTmp);
    }
}

void CCmlAccount::SetServerId(const SString& strId)
{
    if (strId != ms_strServerId)
    {
        ms_strServerId = strId;
        ms_ulStatsWrite = 0;
    }
}

void CCmlAccount::Pulse(bool bMenuVisible)
{
    const unsigned long ulNow = GetTickCount32();
    if (ms_iPending > 0)
    {
        if (CNetHTTPDownloadManagerInterface* pHTTP = Http())
            pHTTP->ProcessQueuedFiles();
    }

    if (!bMenuVisible)
    {
        ms_bWasVisible = false;
        return;
    }

    if (!ms_bWasVisible)
    {
        ms_bWasVisible = true;
        ms_ulNextSession = 0;
        ms_bWantOverview = true;
    }

    if (ulNow >= ms_ulNextSession)
    {
        ms_ulNextSession = ulNow + CML_SESSION_EVERY;
        ReadSession();
    }

    const bool bTicket = HasTicket();
    if (!bTicket)
    {
        if (ms_bHadTicket || ms_bWantOverview)
        {
            ms_bHadTicket = false;
            ms_bWantOverview = false;
            ms_strOverview = "null";
            ms_bOverviewReady = true;
        }
        return;
    }
    ms_bHadTicket = true;

    if ((ms_bWantOverview || ulNow >= ms_ulNextOverview) && !ms_bOverviewPending && ulNow - ms_ulLastOverview >= CML_OVERVIEW_MIN)
        FetchOverview();
}

void CCmlAccount::FetchOverview()
{
    CNetHTTPDownloadManagerInterface* pHTTP = Http();
    if (!pHTTP || !HasTicket())
        return;
    const unsigned long ulNow = GetTickCount32();
    ms_bWantOverview = false;
    ms_ulLastOverview = ulNow;
    ms_ulNextOverview = ulNow + CML_OVERVIEW_EVERY;
    if (pHTTP->QueueFile(SString("%s/game/overview", CML_API), nullptr, nullptr, &CCmlAccount::StaticOverviewDone, Options()))
    {
        ms_bOverviewPending = true;
        ms_iPending++;
    }
}

void CCmlAccount::StaticOverviewDone(const SHttpDownloadResult& result)
{
    ms_bOverviewPending = false;
    ms_iPending = (std::max)(0, ms_iPending - 1);
    if (!result.bSuccess || !result.pData || result.dataSize < 2 || result.dataSize > 256 * 1024 || result.pData[0] != '{')
    {
        if (result.iErrorCode == 401)
        {
            ms_strRejected = ms_strTicket;
            ms_strTicket.clear();
            ms_llTicketExp = 0;
        }
        return;
    }
    ms_strOverview = SString(std::string(result.pData, result.dataSize));
    ms_bOverviewReady = true;
}

bool CCmlAccount::TakeOverview(SString& strOut)
{
    if (!ms_bOverviewReady)
        return false;
    ms_bOverviewReady = false;
    strOut = ms_strOverview;
    return true;
}

void CCmlAccount::Refresh()
{
    ms_ulNextSession = 0;
    ms_bWantOverview = true;
}

void CCmlAccount::Login()
{
    ShellExecuteNonBlocking("open", "cmlauncher://login");
    ms_ulNextSession = 0;
}

void CCmlAccount::ServerOp(const char* szOp, const SString& strServer, const SString& strName, bool bOn, const SString& strConn, unsigned int uiTime, bool bRefresh)
{
    CNetHTTPDownloadManagerInterface* pHTTP = Http();
    if (!pHTTP || !HasTicket() || !ValidAddress(strServer) || ms_iPending > 90)
        return;
    const bool bFav = strcmp(szOp, "fav") == 0;
    SString    strBody("{\"op\":\"%s\",\"server\":%s,\"name\":%s", bFav ? "fav" : "recent", *Json(strServer), *Json(strName.Left(64)));
    if (bFav)
        strBody += bOn ? ",\"on\":true" : ",\"on\":false";
    else
    {
        if (ValidAddress(strConn))
            strBody += ",\"conn\":" + Json(strConn);
        if (uiTime)
            strBody += SString(",\"ts\":%u", uiTime);
    }
    strBody += "}";

    SHttpRequestOptions options = Options();
    options.strRequestMethod = "POST";
    options.strPostData = strBody;
    options.requestHeaders["Content-Type"] = "application/json";
    static int s_iRefreshMark = 0;
    if (pHTTP->QueueFile(SString("%s/game/servers", CML_API), nullptr, bRefresh ? &s_iRefreshMark : nullptr, &CCmlAccount::StaticOpDone, options))
        ms_iPending++;
}

void CCmlAccount::StaticOpDone(const SHttpDownloadResult& result)
{
    ms_iPending = (std::max)(0, ms_iPending - 1);
    if (result.bSuccess && result.pObj)
        ms_bWantOverview = true;
}

void CCmlAccount::CancelJoin()
{
    ms_uiJoinSeq++;
    ms_bJoinPending = false;
    if (!ms_strJoinTicket.empty())
        SecureZeroMemory(&ms_strJoinTicket[0], ms_strJoinTicket.size());
    ms_strJoinTicket.clear();
}

bool CCmlAccount::PrepareJoin(const SString& strAddr)
{
    CancelJoin();
    ReadSession();
    CNetHTTPDownloadManagerInterface* pHTTP = Http();
    if (!pHTTP || !HasTicket() || !ValidAddress(strAddr))
        return false;
    SHttpRequestOptions options = Options();
    options.uiConnectTimeoutMs = 4000;
    options.strRequestMethod = "POST";
    options.strPostData = SString("{\"server\":%s}", *Json(strAddr));
    options.requestHeaders["Content-Type"] = "application/json";
    if (!pHTTP->QueueFile(SString("%s/game/join", CML_API), nullptr, reinterpret_cast<void*>(ms_uiJoinSeq), &CCmlAccount::StaticJoinDone, options))
        return false;
    ms_iPending++;
    ms_bJoinPending = true;
    return true;
}

bool CCmlAccount::JoinPending()
{
    if (ms_bJoinPending)
    {
        if (CNetHTTPDownloadManagerInterface* pHTTP = Http())
            pHTTP->ProcessQueuedFiles();
    }
    return ms_bJoinPending;
}

const SString& CCmlAccount::JoinTicket()
{
    return ms_strJoinTicket;
}

void CCmlAccount::StaticJoinDone(const SHttpDownloadResult& result)
{
    ms_iPending = (std::max)(0, ms_iPending - 1);
    if (!ms_bJoinPending || reinterpret_cast<uintptr_t>(result.pObj) != ms_uiJoinSeq)
        return;
    ms_bJoinPending = false;
    if (!result.bSuccess || !result.pData || result.dataSize < 2 || result.dataSize > 2048 || result.pData[0] != '{')
    {
        WriteDebugEvent(SString("Konto: brak biletu wejscia (%d)", result.iErrorCode));
        return;
    }
    const SString strTicket = JsonField(SString(std::string(result.pData, result.dataSize)), "ticket", true);
    if (TicketOk(strTicket) && strTicket.length() <= CML_MAX_JOIN_TICKET)
        ms_strJoinTicket = strTicket;
}

void CCmlAccount::RequestAvatar(const SString& strPath)
{
    CNetHTTPDownloadManagerInterface* pHTTP = Http();
    if (!pHTTP || !AvatarPathOk(strPath) || ms_AvatarAsked.count(strPath) || ms_AvatarAsked.size() >= CML_MAX_AVATARS)
        return;
    ms_AvatarAsked.insert(strPath);
    SHttpRequestOptions options;
    options.uiConnectionAttempts = 1;
    options.uiConnectTimeoutMs = 8000;
    options.uiMaxRedirects = 0;
    SAvatarJob* pJob = new SAvatarJob{strPath};
    if (pHTTP->QueueFile(SString("%s%s", CML_API, *strPath), nullptr, pJob, &CCmlAccount::StaticAvatarDone, options))
        ms_iPending++;
    else
        delete pJob;
}

void CCmlAccount::StaticAvatarDone(const SHttpDownloadResult& result)
{
    ms_iPending = (std::max)(0, ms_iPending - 1);
    SAvatarJob* pJob = static_cast<SAvatarJob*>(result.pObj);
    if (!pJob)
        return;
    static const unsigned char PNG[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (result.bSuccess && result.pData && result.dataSize > 32 && result.dataSize <= CML_MAX_AVATAR_BYTES && memcmp(result.pData, PNG, 8) == 0)
        ms_Avatars.emplace_back(pJob->strPath, "data:image/png;base64," + Base64(result.pData, result.dataSize));
    else
        ms_AvatarAsked.erase(pJob->strPath);
    delete pJob;
}

bool CCmlAccount::TakeAvatar(SString& strPath, SString& strData)
{
    if (ms_Avatars.empty())
        return false;
    strPath = ms_Avatars.front().first;
    strData = ms_Avatars.front().second;
    ms_Avatars.pop_front();
    return true;
}

void CCmlAccount::SetSyncUid(const SString& strUid)
{
    if (strUid.length() > 15)
        return;
    for (char c : strUid)
    {
        if (!isdigit(static_cast<unsigned char>(c)))
            return;
    }
    CVARS_SET("cml_sync_uid", strUid);
    CCore::GetSingleton().SaveConfig();
    ms_bStateDirty = true;
}

SString CCmlAccount::StateJson()
{
    if (!ms_bStateDirty)
        return ms_strState;
    ms_bStateDirty = false;
    SString strUid;
    CVARS_GET("cml_sync_uid", strUid);
    ms_strState = SString("\"custom\":%s,\"update\":%s,\"syncUid\":%s", *Json(ms_strCustom), *Json(ms_strLatest), *Json(strUid.Left(15)));
    return ms_strState;
}
