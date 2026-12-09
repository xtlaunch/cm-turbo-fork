#include "StdInc.h"
#include "CmlStartTimer.h"
#include "CCmlMenuWeb.h"
#include "CCmlSettings.h"
#include "CCmlAccount.h"
#include <resource.h>

extern HINSTANCE g_hModule;
#include <richedit.h>
#include <atomic>
#include <mutex>
#include <thread>

void CmlCloseConsoleWindow();

CCmlMenuWeb* CCmlMenuWeb::ms_pInstance = nullptr;

static const char* CML_LIST_URL = "https://cmlauncher.pl/servers";
static const char* CML_LIVE_URL = "https://cmlauncher.pl/servers/live";
static const char* CML_LOGOS_URL = "https://cmlauncher.pl/servers/logos";

CCmlMenuWeb::CCmlMenuWeb(CMainMenu* pMenu) : m_pMenu(pMenu)
{
    ms_pInstance = this;
}

struct SCmlProbe
{
    std::mutex                       mutex;
    std::vector<std::pair<SString, int>> found;
    std::atomic<bool>                stop{false};
    std::atomic<bool>                done{false};
    std::thread                      thread;
};

namespace
{
    struct SCmlProbeTarget
    {
        SString     strId;
        sockaddr_in addr;
    };

    void CmlProbeRun(std::shared_ptr<SCmlProbe> pProbe, std::vector<SCmlProbeTarget> targets)
    {
        WSADATA wsa;
        const bool bWsa = WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
        SOCKET     s = bWsa ? socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) : INVALID_SOCKET;
        if (s != INVALID_SOCKET)
        {
            u_long ulNonBlock = 1;
            ioctlsocket(s, FIONBIO, &ulNonBlock);
            int iBuf = 1 << 20;
            setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&iBuf), sizeof(iBuf));
            std::map<std::pair<unsigned long, unsigned short>, size_t> index;
            for (size_t i = 0; i < targets.size(); i++)
                index[{targets[i].addr.sin_addr.s_addr, targets[i].addr.sin_port}] = i;
            std::vector<bool> answered(targets.size(), false);
            const int         iRounds = targets.size() <= 4 ? 4 : 2;
            const DWORD       dwRoundGap = targets.size() <= 4 ? 600 : 1500;
            int               iRound = 0;
            size_t            uiSent = 0;
            DWORD             dwLastSend = GetTickCount32();
            while (!pProbe->stop)
            {
                const DWORD dwNow = GetTickCount32();
                if (uiSent < targets.size())
                {
                    for (int k = 0; k < 16 && uiSent < targets.size(); uiSent++)
                    {
                        if (answered[uiSent])
                            continue;
                        sendto(s, "c", 1, 0, reinterpret_cast<const sockaddr*>(&targets[uiSent].addr), sizeof(sockaddr_in));
                        k++;
                    }
                    dwLastSend = dwNow;
                }
                else if (iRound + 1 < iRounds && dwNow - dwLastSend > dwRoundGap)
                {
                    iRound++;
                    uiSent = 0;
                    continue;
                }
                else if (dwNow - dwLastSend > 2500)
                    break;

                fd_set fds;
                FD_ZERO(&fds);
                FD_SET(s, &fds);
                timeval tv = {0, 15000};
                if (select(0, &fds, nullptr, nullptr, &tv) <= 0)
                    continue;
                for (int n = 0; n < 512; n++)
                {
                    char        buf[32];
                    sockaddr_in from = {};
                    int         iFromLen = sizeof(from);
                    const int   iLen = recvfrom(s, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from), &iFromLen);
                    if (iLen < 0)
                    {
                        if (WSAGetLastError() == WSAECONNRESET)
                            continue;
                        break;
                    }
                    if (iLen < 5 || iLen > 9 || memcmp(buf, "CML1", 4) != 0)
                        continue;
                    int iPort = 0;
                    for (int i = 4; i < iLen; i++)
                    {
                        if (buf[i] < '0' || buf[i] > '9')
                        {
                            iPort = 0;
                            break;
                        }
                        iPort = iPort * 10 + (buf[i] - '0');
                    }
                    auto it = index.find({from.sin_addr.s_addr, from.sin_port});
                    if (iPort < 1 || iPort > 65535 || it == index.end() || answered[it->second])
                        continue;
                    answered[it->second] = true;
                    std::lock_guard<std::mutex> lock(pProbe->mutex);
                    pProbe->found.emplace_back(targets[it->second].strId, iPort);
                }
            }
            closesocket(s);
        }
        if (bWsa)
            WSACleanup();
        pProbe->done = true;
    }
}

void CCmlMenuWeb::StartProbe(const SString& strList, bool bOne)
{
    if (bOne ? !!m_pProbeOne : !!m_pProbe)
        return;
    const unsigned long ulNow = GetTickCount32();
    if (!bOne && m_ulProbeAt && ulNow - m_ulProbeAt < 15000)
        return;

    std::vector<SString> lines;
    strList.Split("\n", lines);
    std::vector<SCmlProbeTarget> targets;
    std::set<SString>            seen;
    for (const SString& line : lines)
    {
        SString strHost, strPort;
        if (targets.size() >= 6000 || line.length() > 21 || !line.Split(":", &strHost, &strPort) || strHost.length() < 7 || strHost.length() > 15 ||
            strPort.empty() || strPort.length() > 5)
            continue;
        bool bOk = true;
        int  iDots = 0;
        for (char c : strHost)
        {
            if (c == '.')
                iDots++;
            else if (!isdigit(static_cast<unsigned char>(c)))
                bOk = false;
        }
        for (char c : strPort)
            if (!isdigit(static_cast<unsigned char>(c)))
                bOk = false;
        const int     iPort = atoi(strPort);
        unsigned long ulAddr = inet_addr(strHost);
        if (!bOk || iDots != 3 || iPort < 1 || iPort + 123 > 65535 || ulAddr == INADDR_NONE || ulAddr == 0 || !seen.insert(line).second)
            continue;
        SCmlProbeTarget t;
        t.strId = line;
        t.addr = {};
        t.addr.sin_family = AF_INET;
        t.addr.sin_addr.s_addr = ulAddr;
        t.addr.sin_port = htons(static_cast<unsigned short>(iPort + 123));
        targets.push_back(t);
    }
    if (targets.empty())
    {
        if (bOne)
            Run("if(window.cmMenu&&window.cmMenu.probeOne)window.cmMenu.probeOne(" + JsString(strList.Left(32)) + ",-1);");
        return;
    }
    if (bOne)
    {
        if (targets.size() != 1)
            return;
        m_strProbeOne = targets[0].strId;
        m_pProbeOne = std::make_shared<SCmlProbe>();
        m_pProbeOne->thread = std::thread(CmlProbeRun, m_pProbeOne, std::move(targets));
        return;
    }

    m_ulProbeAt = ulNow | 1;
    m_pProbe = std::make_shared<SCmlProbe>();
    m_pProbe->thread = std::thread(CmlProbeRun, m_pProbe, std::move(targets));
}

void CCmlMenuWeb::StopProbe()
{
    for (auto* pp : {&m_pProbe, &m_pProbeOne})
    {
        if (!*pp)
            continue;
        (*pp)->stop = true;
        if ((*pp)->thread.joinable())
            (*pp)->thread.join();
        pp->reset();
    }
}

void CCmlMenuWeb::PulseProbe()
{
    if (m_pProbeOne && m_pProbeOne->done)
    {
        int iPort = 0;
        {
            std::lock_guard<std::mutex> lock(m_pProbeOne->mutex);
            if (!m_pProbeOne->found.empty())
                iPort = m_pProbeOne->found[0].second;
        }
        if (m_pProbeOne->thread.joinable())
            m_pProbeOne->thread.join();
        m_pProbeOne.reset();
        Run(SString("if(window.cmMenu&&window.cmMenu.probeOne)window.cmMenu.probeOne(%s,%d);", *JsString(m_strProbeOne), iPort));
    }
    if (!m_pProbe)
        return;
    std::vector<std::pair<SString, int>> found;
    {
        std::lock_guard<std::mutex> lock(m_pProbe->mutex);
        found.swap(m_pProbe->found);
    }
    const bool bDone = m_pProbe->done;
    if (!found.empty() || bDone)
    {
        SString strJson;
        for (const auto& f : found)
            strJson += SString("%s\"%s\":%d", strJson.empty() ? "" : ",", *f.first, f.second);
        Run(SString("if(window.cmMenu&&window.cmMenu.fork)window.cmMenu.fork({%s},%s);", *strJson, bDone ? "true" : "false"));
    }
    if (bDone)
    {
        m_pProbe->stop = true;
        if (m_pProbe->thread.joinable())
            m_pProbe->thread.join();
        m_pProbe.reset();
    }
}

CCmlMenuWeb::~CCmlMenuWeb()
{
    StopProbe();
    CmlCloseConsoleWindow();
    if (ms_pInstance == this)
        ms_pInstance = nullptr;
    Destroy();
}

SString CCmlMenuWeb::BaseDir() const
{
    return PathConform(CalcMTASAPath(PathJoin("mta", "cgui", "cmmenu"))).Replace("\\", "/");
}

namespace
{
    SString CmlClipboardGet()
    {
        SString out;
        if (!OpenClipboard(nullptr))
            return out;
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT))
        {
            if (const wchar_t* w = static_cast<const wchar_t*>(GlobalLock(h)))
            {
                const size_t cap = GlobalSize(h) / sizeof(wchar_t);
                size_t       len = 0;
                while (len < cap && len < 8192 && w[len])
                    ++len;
                const int n = WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
                if (n > 0)
                {
                    std::string buf(static_cast<size_t>(n), '\0');
                    WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), buf.data(), n, nullptr, nullptr);
                    out = buf;
                }
                GlobalUnlock(h);
            }
        }
        CloseClipboard();
        return out;
    }

    void CmlClipboardSet(const SString& text)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.length()), nullptr, 0);
        if (n <= 0 || !OpenClipboard(nullptr))
            return;
        EmptyClipboard();
        if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (static_cast<size_t>(n) + 1) * sizeof(wchar_t)))
        {
            if (wchar_t* w = static_cast<wchar_t*>(GlobalLock(h)))
            {
                MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.length()), w, n);
                w[n] = 0;
                GlobalUnlock(h);
                if (!SetClipboardData(CF_UNICODETEXT, h))
                    GlobalFree(h);
            }
            else
                GlobalFree(h);
        }
        CloseClipboard();
    }
}

namespace
{
    std::wstring CmlWide(const SString& s)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.length()), nullptr, 0);
        std::wstring w(n > 0 ? static_cast<size_t>(n) : 0, L'\0');
        if (n > 0)
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.length()), w.data(), n);
        return w;
    }

    SString CmlNarrow(const std::wstring& w)
    {
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.length()), nullptr, 0, nullptr, nullptr);
        std::string s(n > 0 ? static_cast<size_t>(n) : 0, '\0');
        if (n > 0)
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.length()), s.data(), n, nullptr, nullptr);
        return s;
    }

    COLORREF CmlLineColor(const SString& line)
    {
        const SString low = line.ToLower();
        if (low.Contains("error") || low.Contains("failed") || low.Contains("nie uda"))
            return RGB(0xFF, 0x8A, 0x83);
        if (low.Contains("warning") || low.Contains("ostrze"))
            return RGB(0xF2, 0xB1, 0x38);
        if (low.BeginsWith("[input]"))
            return RGB(0x5D, 0x62, 0x6A);
        return RGB(0xA3, 0xA8, 0xB0);
    }

    class CmlConsoleWindow
    {
    public:
        static CmlConsoleWindow& Get()
        {
            static CmlConsoleWindow inst;
            return inst;
        }

        bool IsOpen() const { return m_bOpen.load(); }

        void SetHistory(std::vector<SString>&& entries)
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_NewHistory = std::move(entries);
        }

        void Push(const SString& line)
        {
            HWND h = nullptr;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Lines.push_back(line);
                if (m_Lines.size() > kMaxLines)
                    m_Lines.erase(m_Lines.begin(), m_Lines.begin() + (m_Lines.size() - kMaxLines));
                if (m_bOpen.load())
                {
                    m_Pending.push_back(line);
                    h = m_hWnd;
                }
            }
            if (h && !m_bFlushQueued.exchange(true))
                PostMessageW(h, WM_APP + 1, 0, 0);
        }

        void Open()
        {
            if (m_bOpen.load() || m_bStarting.load())
            {
                Focus();
                return;
            }
            SString strPos;
            CVARS_GET("cml_conwin", strPos);
            m_StartRect = DefaultRect(strPos);
            m_bStarting = true;
            std::thread(&CmlConsoleWindow::ThreadMain, this).detach();
        }

        void Close()
        {
            HWND h = nullptr;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                h = m_hWnd;
            }
            if (h)
                PostMessageW(h, WM_CLOSE, 0, 0);
        }

        void Focus()
        {
            HWND h = nullptr;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                h = m_hWnd;
            }
            if (h)
                PostMessageW(h, WM_APP + 2, 0, 0);
        }

        void Pulse()
        {
            std::vector<SString> commands;
            SString              strPos;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                commands.swap(m_Commands);
                strPos.swap(m_strSavePos);
            }
            if (!strPos.empty())
                CVARS_SET("cml_conwin", strPos);
            if (!commands.empty())
            {
                if (CConsole* pConsole = CLocalGUI::GetSingleton().GetConsole())
                    for (const SString& cmd : commands)
                        pConsole->ExecuteCmlInput(cmd);
            }
        }

    private:
        static constexpr size_t   kMaxLines = 500;
        static constexpr COLORREF kBg = RGB(0x0E, 0x0F, 0x11);
        static constexpr COLORREF kField = RGB(0x12, 0x13, 0x16);
        static constexpr COLORREF kText = RGB(0xEE, 0xF0, 0xF2);
        static constexpr COLORREF kAccent = RGB(0xA8, 0x55, 0xF7);
        static constexpr COLORREF kLine = RGB(0x1F, 0x21, 0x25);
        static constexpr int      kInputH = 40;

        std::mutex           m_Mutex;
        std::atomic<bool>    m_bOpen{false};
        std::atomic<bool>    m_bStarting{false};
        std::atomic<bool>    m_bFlushQueued{false};
        RECT                 m_StartRect{};
        HWND                 m_hWnd = nullptr;
        HWND                 m_hLog = nullptr;
        HWND                 m_hInput = nullptr;
        HFONT                m_hFont = nullptr;
        HBRUSH               m_hField = nullptr;
        std::vector<SString> m_Lines;
        std::vector<SString> m_Pending;
        std::vector<SString> m_Commands;
        SString              m_strSavePos;
        std::vector<SString> m_History;
        std::vector<SString> m_NewHistory;
        int                  m_iHistPos = -1;
        int                  m_iLogLines = 0;

        static RECT DefaultRect(const SString& strPos)
        {
            int x = 0, y = 0, w = 0, h = 0;
            if (sscanf(strPos.c_str(), "%d %d %d %d", &x, &y, &w, &h) == 4 && w >= 400 && h >= 240)
            {
                RECT r = {x, y, x + w, y + h};
                if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL))
                    return r;
            }
            HMONITOR hGame = MonitorFromWindow(CCore::GetSingleton().GetHookedWindow(), MONITOR_DEFAULTTOPRIMARY);
            struct Pick
            {
                HMONITOR game;
                HMONITOR other;
            } pick = {hGame, nullptr};
            EnumDisplayMonitors(
                nullptr, nullptr,
                [](HMONITOR hMon, HDC, LPRECT, LPARAM lp) -> BOOL
                {
                    Pick* p = reinterpret_cast<Pick*>(lp);
                    if (hMon != p->game && !p->other)
                        p->other = hMon;
                    return TRUE;
                },
                reinterpret_cast<LPARAM>(&pick));
            MONITORINFO mi = {sizeof(mi)};
            GetMonitorInfoW(pick.other ? pick.other : hGame, &mi);
            const RECT& wa = mi.rcWork;
            w = std::min<int>(1000, wa.right - wa.left - 80);
            h = std::min<int>(560, wa.bottom - wa.top - 80);
            x = wa.left + (wa.right - wa.left - w) / 2;
            y = wa.top + (wa.bottom - wa.top - h) / 2;
            return {x, y, x + w, y + h};
        }

        void ThreadMain()
        {
            if (!LoadLibraryW(L"Msftedit.dll"))
            {
                m_bStarting = false;
                return;
            }
            HINSTANCE hInst = GetModuleHandleW(nullptr);
            WNDCLASSEXW wc = {sizeof(wc)};
            wc.lpfnWndProc = &CmlConsoleWindow::WndProc;
            wc.hInstance = hInst;
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            wc.lpszClassName = L"CmlConsoleWindow";
            wc.hIcon = LoadIconW(g_hModule, MAKEINTRESOURCEW(IDI_ICON1));
            RegisterClassExW(&wc);
            if (!m_hField)
                m_hField = CreateSolidBrush(kField);
            if (!m_hFont)
                m_hFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

            const RECT& rc = m_StartRect;
            HWND        hWnd = CreateWindowExW(WS_EX_APPWINDOW, L"CmlConsoleWindow", L"Konsola - CM Turbo", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInst, nullptr);
            if (!hWnd)
            {
                m_bStarting = false;
                return;
            }
            DarkTitle(hWnd);
            m_hLog = CreateWindowExW(0, L"RICHEDIT50W", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_NOHIDESEL, 0, 0, 10, 10, hWnd, nullptr, hInst, nullptr);
            m_hInput = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hWnd, nullptr, hInst, nullptr);
            SendMessageW(m_hLog, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFont), TRUE);
            SendMessageW(m_hInput, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFont), TRUE);
            SendMessageW(m_hLog, EM_SETBKGNDCOLOR, 0, kBg);
            SendMessageW(m_hLog, EM_EXLIMITTEXT, 0, 8 * 1024 * 1024);
            SendMessageW(m_hLog, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(12, 12));
            SendMessageW(m_hInput, EM_SETLIMITTEXT, 255, 0);
            SetWindowLongPtrW(m_hInput, GWLP_USERDATA, SetWindowLongPtrW(m_hInput, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&CmlConsoleWindow::InputProc)));

            std::vector<SString> initial;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_hWnd = hWnd;
                initial = m_Lines;
                m_Pending.clear();
                m_bOpen = true;
                m_bStarting = false;
            }
            m_iLogLines = 0;
            Layout();
            SendMessageW(m_hLog, WM_SETREDRAW, FALSE, 0);
            for (const SString& line : initial)
                Append(line);
            SendMessageW(m_hLog, WM_SETREDRAW, TRUE, 0);
            ScrollBottom();
            ShowWindow(hWnd, SW_SHOWNORMAL);
            SetForegroundWindow(hWnd);
            SetFocus(m_hInput);

            MSG msg;
            while (GetMessageW(&msg, nullptr, 0, 0) > 0)
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        void DarkTitle(HWND hWnd)
        {
            if (HMODULE hDwm = LoadLibraryW(L"dwmapi.dll"))
            {
                using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
                if (auto fn = reinterpret_cast<Fn>(GetProcAddress(hDwm, "DwmSetWindowAttribute")))
                {
                    BOOL     dark = TRUE;
                    COLORREF cap = kBg;
                    fn(hWnd, 20, &dark, sizeof(dark));
                    fn(hWnd, 35, &cap, sizeof(cap));
                }
            }
        }

        void SavePos()
        {
            WINDOWPLACEMENT wp = {sizeof(wp)};
            if (!GetWindowPlacement(m_hWnd, &wp))
                return;
            const RECT&                 r = wp.rcNormalPosition;
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_strSavePos = SString("%d %d %d %d", r.left, r.top, r.right - r.left, r.bottom - r.top);
        }

        void Layout()
        {
            RECT rc;
            GetClientRect(m_hWnd, &rc);
            const int w = rc.right, h = rc.bottom;
            MoveWindow(m_hLog, 0, 0, w, std::max(0, h - kInputH - 1), TRUE);
            const int ih = 20;
            MoveWindow(m_hInput, 34, h - kInputH + (kInputH - ih) / 2, std::max(10, w - 48), ih, TRUE);
            InvalidateRect(m_hWnd, nullptr, TRUE);
        }

        bool AtBottom()
        {
            SCROLLINFO si = {sizeof(si), SIF_ALL};
            if (!GetScrollInfo(m_hLog, SB_VERT, &si) || si.nMax <= 0)
                return true;
            return si.nPos + static_cast<int>(si.nPage) >= si.nMax - 20;
        }

        void ScrollBottom() { SendMessageW(m_hLog, WM_VSCROLL, SB_BOTTOM, 0); }

        void Append(const SString& line)
        {
            std::wstring w = CmlWide(line);
            w += L"\r\n";
            const LONG end = static_cast<LONG>(GetWindowTextLengthW(m_hLog));
            CHARRANGE  cr = {end, end};
            SendMessageW(m_hLog, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&cr));
            CHARFORMAT2W cf = {};
            cf.cbSize = sizeof(cf);
            cf.dwMask = CFM_COLOR;
            cf.crTextColor = CmlLineColor(line);
            SendMessageW(m_hLog, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
            SendMessageW(m_hLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(w.c_str()));
            ++m_iLogLines;
        }

        void Flush()
        {
            m_bFlushQueued = false;
            std::vector<SString> pending;
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                pending.swap(m_Pending);
            }
            if (pending.empty())
                return;
            const bool bBottom = AtBottom();
            POINT      pos = {};
            SendMessageW(m_hLog, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&pos));
            CHARRANGE sel = {};
            SendMessageW(m_hLog, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&sel));
            if (!bBottom || sel.cpMin != sel.cpMax)
            {
                size_t uiWaiting = 0;
                {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    pending.insert(pending.end(), m_Pending.begin(), m_Pending.end());
                    if (pending.size() > 2000)
                        pending.erase(pending.begin(), pending.begin() + (pending.size() - 2000));
                    m_Pending.swap(pending);
                    uiWaiting = m_Pending.size();
                }
                SetWindowTextW(m_hWnd, (L"Konsola - CM Turbo (nowe linie: " + std::to_wstring(uiWaiting) + L")").c_str());
                SetTimer(m_hWnd, 1, 300, nullptr);
                return;
            }
            KillTimer(m_hWnd, 1);
            SetWindowTextW(m_hWnd, L"Konsola - CM Turbo");
            SendMessageW(m_hLog, WM_SETREDRAW, FALSE, 0);
            for (const SString& line : pending)
                Append(line);
            Trim();
            SendMessageW(m_hLog, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&sel));
            if (bBottom)
                ScrollBottom();
            else
                SendMessageW(m_hLog, EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&pos));
            SendMessageW(m_hLog, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(m_hLog, nullptr, TRUE);
        }

        void Trim()
        {
            if (m_iLogLines <= static_cast<int>(kMaxLines) + 100)
                return;
            const int  cut = m_iLogLines - static_cast<int>(kMaxLines);
            const LONG idx = static_cast<LONG>(SendMessageW(m_hLog, EM_LINEINDEX, cut, 0));
            if (idx <= 0)
                return;
            CHARRANGE cr = {0, idx};
            SendMessageW(m_hLog, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&cr));
            SendMessageW(m_hLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
            m_iLogLines -= cut;
        }

        void Submit()
        {
            const int    n = GetWindowTextLengthW(m_hInput);
            std::wstring w(static_cast<size_t>(n) + 1, L'\0');
            GetWindowTextW(m_hInput, w.data(), n + 1);
            w.resize(static_cast<size_t>(n));
            SString cmd = CmlNarrow(w);
            cmd = cmd.Replace("\r", " ").Replace("\n", " ");
            while (!cmd.empty() && cmd.back() == ' ')
                cmd.pop_back();
            if (cmd.empty())
                return;
            if (m_History.empty() || m_History.back() != cmd)
                m_History.push_back(cmd);
            if (m_History.size() > 128)
                m_History.erase(m_History.begin());
            m_iHistPos = -1;
            SetWindowTextW(m_hInput, L"");
            ScrollBottom();
            std::lock_guard<std::mutex> lock(m_Mutex);
            if (m_Commands.size() < 20)
                m_Commands.push_back(cmd.Left(255));
        }

        void History(int dir)
        {
            if (m_iHistPos < 0)
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                if (!m_NewHistory.empty())
                    m_History.swap(m_NewHistory);
                m_NewHistory.clear();
            }
            if (m_History.empty())
                return;
            if (m_iHistPos < 0)
                m_iHistPos = static_cast<int>(m_History.size());
            m_iHistPos = std::max(0, std::min(static_cast<int>(m_History.size()), m_iHistPos + dir));
            const std::wstring w = m_iHistPos < static_cast<int>(m_History.size()) ? CmlWide(m_History[m_iHistPos]) : std::wstring();
            SetWindowTextW(m_hInput, w.c_str());
            SendMessageW(m_hInput, EM_SETSEL, w.length(), w.length());
        }

        void Paint()
        {
            PAINTSTRUCT ps;
            HDC         dc = BeginPaint(m_hWnd, &ps);
            RECT        rc;
            GetClientRect(m_hWnd, &rc);
            RECT   line = {0, rc.bottom - kInputH - 1, rc.right, rc.bottom - kInputH};
            RECT   field = {0, rc.bottom - kInputH, rc.right, rc.bottom};
            HBRUSH hLine = CreateSolidBrush(kLine);
            FillRect(dc, &line, hLine);
            DeleteObject(hLine);
            FillRect(dc, &field, m_hField);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kAccent);
            HGDIOBJ old = SelectObject(dc, m_hFont);
            RECT    pr = {14, field.top, 32, field.bottom};
            DrawTextW(dc, L">", 1, &pr, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            SelectObject(dc, old);
            EndPaint(m_hWnd, &ps);
        }

        static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
        {
            CmlConsoleWindow& self = Get();
            if (self.m_hWnd != hWnd)
                return DefWindowProcW(hWnd, msg, wp, lp);
            switch (msg)
            {
                case WM_APP + 1:
                case WM_TIMER:
                    self.Flush();
                    return 0;
                case WM_APP + 2:
                    if (IsIconic(hWnd))
                        ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                    SetFocus(self.m_hInput);
                    return 0;
                case WM_SIZE:
                    self.Layout();
                    return 0;
                case WM_PAINT:
                    self.Paint();
                    return 0;
                case WM_ERASEBKGND:
                    return 1;
                case WM_CTLCOLOREDIT:
                    SetTextColor(reinterpret_cast<HDC>(wp), kText);
                    SetBkColor(reinterpret_cast<HDC>(wp), kField);
                    return reinterpret_cast<LRESULT>(self.m_hField);
                case WM_SETFOCUS:
                    SetFocus(self.m_hInput);
                    return 0;
                case WM_GETMINMAXINFO:
                    reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {420, 260};
                    return 0;
                case WM_CLOSE:
                    self.SavePos();
                    {
                        std::lock_guard<std::mutex> lock(self.m_Mutex);
                        self.m_bOpen = false;
                        self.m_hWnd = nullptr;
                        self.m_Pending.clear();
                    }
                    DestroyWindow(hWnd);
                    PostQuitMessage(0);
                    return 0;
            }
            return DefWindowProcW(hWnd, msg, wp, lp);
        }

        static LRESULT CALLBACK InputProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
        {
            CmlConsoleWindow& self = Get();
            const auto        old = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
            if (msg == WM_KEYDOWN)
            {
                if (wp == VK_RETURN)
                {
                    self.Submit();
                    return 0;
                }
                if (wp == VK_UP || wp == VK_DOWN)
                {
                    self.History(wp == VK_UP ? -1 : 1);
                    return 0;
                }
                if (wp == VK_PRIOR || wp == VK_NEXT)
                {
                    SendMessageW(self.m_hLog, WM_VSCROLL, wp == VK_PRIOR ? SB_PAGEUP : SB_PAGEDOWN, 0);
                    return 0;
                }
            }
            if (msg == WM_CHAR && (wp == L'\r' || wp == L'\n'))
                return 0;
            return CallWindowProcW(old, hWnd, msg, wp, lp);
        }
    };
}

bool CCmlMenuWeb::ShowRichPresenceConsent()
{
    if (!ShowDialog("Status w Discordzie",
                    "Masz w\xc5\x82\xc4\x85" "czony status w Discordzie. Czy serwery mog\xc4\x85 przekazywa\xc4\x87 do niego swoje dane? Obejmuje to tw\xc3\xb3j identyfikator gracza.",
                    MB_BUTTON_YES | MB_BUTTON_NO | MB_ICON_QUESTION, nullptr))
        return false;
    ms_pInstance->m_bDlgConsent = true;
    return true;
}

bool CCmlMenuWeb::ShowDialog(const SString& strTitle, const SString& strText, unsigned int uiFlags, GUI_CALLBACK* pHandler)
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || p->m_bFailed || (p->m_bReady && !p->m_pView))
        return false;
    delete p->m_pDialogHandler;
    p->m_pDialogHandler = pHandler ? new GUI_CALLBACK(*pHandler) : nullptr;
    p->m_bDlgConsent = false;
    ++p->m_uiDialogGen;
    SString strButtons;
    auto    add = [&strButtons](const char* sz) {
        if (!strButtons.empty())
            strButtons += ",";
        strButtons += SString("\"%s\"", sz);
    };
    if (uiFlags & MB_BUTTON_OK)
        add("ok");
    if (uiFlags & MB_BUTTON_YES)
        add("yes");
    if (uiFlags & MB_BUTTON_NO)
        add("no");
    if (uiFlags & MB_BUTTON_CANCEL)
        add("cancel");
    const char* szIcon = (uiFlags & MB_ICON_ERROR) ? "error" : (uiFlags & MB_ICON_WARNING) ? "warning" : (uiFlags & MB_ICON_QUESTION) ? "question" : "info";
    p->m_strDialog = SString("{\"title\":%s,\"text\":%s,\"icon\":\"%s\",\"buttons\":[%s]}", *JsString(strTitle.Left(200)), *JsString(strText.Left(2000)), szIcon, *strButtons);
    p->m_bDialog = true;
    p->m_strDlgTitle = strTitle;
    p->m_strDlgText = strText;
    p->m_uiDlgFlags = uiFlags;
    if (p->m_bReady)
        p->Run("if(window.cmMenu&&window.cmMenu.dialog)window.cmMenu.dialog(" + p->m_strDialog + ");");
    return true;
}

void CCmlMenuWeb::MarkFailed()
{
    m_bFailed = true;
    if (!m_bDialog)
        return;
    m_bDialog = false;
    GUI_CALLBACK* pHandler = m_pDialogHandler;
    m_pDialogHandler = nullptr;
    const SString strTitle = m_strDlgTitle, strText = m_strDlgText;
    CCore::GetSingleton().ShowMessageBox(strTitle, strText, m_uiDlgFlags, pHandler);
    delete pHandler;
}

void CCmlMenuWeb::HideDialog()
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || !p->m_bDialog)
        return;
    p->m_bDialog = false;
    delete p->m_pDialogHandler;
    p->m_pDialogHandler = nullptr;
    p->Run("if(window.cmMenu&&window.cmMenu.dialog)window.cmMenu.dialog(null);");
}

bool CCmlMenuWeb::SetTransfer(bool bVisible, uint64_t uiDone, uint64_t uiTotal)
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || !p->m_bReady || !p->m_pView)
        return false;
    if (!bVisible)
    {
        if (p->m_bTransfer)
        {
            p->m_bTransfer = false;
            p->m_strTransfer = "";
            p->m_strTransferSent = "";
            p->Run("if(window.cmMenu&&window.cmMenu.transfer)window.cmMenu.transfer(null);");
        }
        return true;
    }
    p->m_bTransfer = true;
    p->m_strTransfer = SString("{\"done\":%.0f,\"total\":%.0f}", static_cast<double>(uiDone), static_cast<double>(uiTotal));
    return true;
}

bool CCmlMenuWeb::RequestNick()
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || !p->m_bReady || !p->m_pView)
        return false;
    p->m_bNick = true;
    SString strNick;
    CVARS_GET("nick", strNick);
    p->Run("if(window.cmMenu&&window.cmMenu.nick)window.cmMenu.nick({\"nick\":" + JsString(strNick) + "});");
    return true;
}

bool CCmlMenuWeb::ShowPassword(const SString& strHost, unsigned short usPort, bool bWrong)
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || p->m_bFailed || (p->m_bReady && !p->m_pView) || strHost.empty() || !usPort)
        return false;
    p->m_bPw = true;
    p->m_strPwHost = strHost.Left(128);
    p->m_usPwPort = usPort;
    p->m_strPw = SString("{\"host\":%s,\"port\":%u,\"wrong\":%s}", *JsString(p->m_strPwHost), static_cast<unsigned int>(usPort), bWrong ? "true" : "false");
    if (p->m_bReady)
        p->Run("if(window.cmMenu&&window.cmMenu.password)window.cmMenu.password(" + p->m_strPw + ");");
    return true;
}

void CCmlMenuWeb::HidePassword()
{
    CCmlMenuWeb* p = ms_pInstance;
    if (!p || !p->m_bPw)
        return;
    p->m_bPw = false;
    p->Run("if(window.cmMenu&&window.cmMenu.password)window.cmMenu.password(null);");
}

void CCmlMenuWeb::SendOverlays()
{
    if (m_bPw)
        Run("if(window.cmMenu&&window.cmMenu.password)window.cmMenu.password(" + m_strPw + ");");
    if (m_bDialog)
        Run("if(window.cmMenu&&window.cmMenu.dialog)window.cmMenu.dialog(" + m_strDialog + ");");
    if (m_bNick)
    {
        SString strNick;
        CVARS_GET("nick", strNick);
        Run("if(window.cmMenu&&window.cmMenu.nick)window.cmMenu.nick({\"nick\":" + JsString(strNick) + "});");
    }
}

void CmlCloseConsoleWindow()
{
    CmlConsoleWindow::Get().Close();
}

SString CCmlMenuWeb::JsString(const SString& str)
{
    SString out = "\"";
    for (size_t i = 0; i < str.length(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(str[i]);
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += static_cast<char>(c);
        }
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else if (c == '<')
            out += "\\x3c";
        else if (c < 0x20)
            out += ' ';
        else if (c == 0xE2 && i + 2 < str.length() && static_cast<unsigned char>(str[i + 1]) == 0x80 &&
                 (static_cast<unsigned char>(str[i + 2]) == 0xA8 || static_cast<unsigned char>(str[i + 2]) == 0xA9))
        {
            out += static_cast<unsigned char>(str[i + 2]) == 0xA8 ? "\\u2028" : "\\u2029";
            i += 2;
        }
        else
            out += static_cast<char>(c);
    }
    return out + "\"";
}

void CCmlMenuWeb::PushBench()
{
    if (ms_pInstance && ms_pInstance->m_pView && ms_pInstance->m_bReady)
        ms_pInstance->Run("if(window.cmSettings&&window.cmSettings.bench)window.cmSettings.bench(" + SString(CCmlFrameProf::ResultsJson()) + ");");
}

void CCmlMenuWeb::OnSideButton(int iButton)
{
    if (ms_pInstance)
        ms_pInstance->Run(SString("if(window.cmSettings&&window.cmSettings.side)window.cmSettings.side(%d);", iButton));
}

void CCmlMenuWeb::Run(const SString& strCode)
{
    if (m_pView && m_bReady)
        m_pView->ExecuteJavascript(strCode);
}

bool CCmlMenuWeb::TryCreate()
{
    if (m_bFailed || m_pView)
        return m_pView != nullptr;

    unsigned long ulNow = GetTickCount32();
    if (ulNow < m_ulNextAttempt)
        return false;
    m_ulNextAttempt = ulNow + 1000;

    if (!FileExists(PathJoin(BaseDir(), "index.html")) || ++m_uiAttempts > 20)
    {
        WriteDebugEvent(SString("CCmlMenuWeb: brak menu w %s (proba %u)", *BaseDir(), m_uiAttempts));
        MarkFailed();
        return false;
    }

    CWebCoreInterface* pWebCore = g_pCore->GetWebCore();
    if (!pWebCore)
        return false;

    CVector2D vecRes = g_pCore->GetGUI()->GetResolution();
    uint      uiWidth = static_cast<uint>(vecRes.fX);
    uint      uiHeight = static_cast<uint>(vecRes.fY);

    m_pItem = g_pCore->GetGraphics()->GetRenderItemManager()->CreateWebBrowser(uiWidth, uiHeight);
    if (!m_pItem)
        return false;

    m_pView = pWebCore->CreateWebView(uiWidth, uiHeight, true, m_pItem, true);
    if (!m_pView)
    {
        SAFE_RELEASE(m_pItem);
        return false;
    }

    m_pView->SetWebBrowserEvents(this);
    m_pView->Initialise();

    m_pElement = g_pCore->GetGUI()->CreateWebBrowser(static_cast<CGUIElement*>(nullptr));
    if (!m_pElement)
    {
        Destroy();
        MarkFailed();
        return false;
    }

    m_pElement->LoadFromWebView(m_pView);
    m_pElement->SetPosition(CVector2D(0.0f, 0.0f), false);
    m_pElement->SetSize(CVector2D(vecRes.fX, vecRes.fY), false);
    m_pElement->SetFrameEnabled(false);
    m_pElement->SetVisible(false);
    m_pElement->MoveToBack();

    WriteDebugEvent(SString("CCmlMenuWeb: utworzono %ux%u, %s", uiWidth, uiHeight, *BaseDir()));
    return true;
}

void CCmlMenuWeb::Events_OnCreated()
{
    WriteDebugEvent("CCmlMenuWeb: przegladarka gotowa");
    CmlStartMark("menu CEF gotowe");
    if (m_pView)
        m_pView->LoadURL("http://mta/local/index.html", false);
}

void CCmlMenuWeb::Destroy()
{
    m_bReady = false;
    if (CNetHTTPDownloadManagerInterface* pHTTP = g_pCore->GetNetwork() ? g_pCore->GetNetwork()->GetHTTPDownloadManager(EDownloadMode::CORE_ASE_LIST) : nullptr)
    {
        pHTTP->CancelDownload(this, &CCmlMenuWeb::StaticListDone);
        pHTTP->CancelDownload(this, &CCmlMenuWeb::StaticLiveDone);
    }
    m_bListPending = m_bLivePending = m_bLogosPending = false;
    if (CConsole* pConsole = CLocalGUI::GetSingleton().GetConsole())
        pConsole->SetCmlHidden(false);
    if (m_pView)
        m_pView->ClearWebBrowserEvents(this);
    if (m_pElement)
    {
        g_pCore->GetGUI()->DestroyElementRecursive(m_pElement);
        m_pElement = nullptr;
    }
    if (m_pView)
    {
        if (CWebCoreInterface* pWebCore = g_pCore->GetWebCoreUnchecked())
            pWebCore->DestroyWebView(m_pView);
        m_pView = nullptr;
    }
    SAFE_RELEASE(m_pItem);
}

void CCmlMenuWeb::OnConsoleText(const char* szText)
{
    if (!ms_pInstance || !szText)
        return;
    std::vector<SString>& lines = ms_pInstance->m_PendingLines;
    SString               strText = szText;
    std::vector<SString>  parts;
    strText.Split("\n", parts);
    for (SString& part : parts)
    {
        part = part.Replace("\r", "");
        if (part.empty())
            continue;
        lines.push_back(part.Left(400));
        CmlConsoleWindow::Get().Push(part.Left(400));
    }
    if (lines.size() > 500)
        lines.erase(lines.begin(), lines.begin() + (lines.size() - 500));
}

void CCmlMenuWeb::OnChatText(const char* szText, bool bColorCoded)
{
    if (!ms_pInstance || !szText || !*szText)
        return;
    SYSTEMTIME time;
    GetLocalTime(&time);
    const SString        strPrefix("[%02d:%02d] ", time.wHour, time.wMinute);
    SString              strText = szText;
    if (bColorCoded)
        strText = SharedUtil::RemoveColorCodes(szText);
    std::vector<SString> parts;
    strText.Split("\n", parts);
    std::vector<SString>& lines = ms_pInstance->m_PendingChat;
    for (SString& part : parts)
    {
        part = part.Replace("\r", "");
        if (part.empty())
            continue;
        lines.push_back(strPrefix + part.Left(400));
    }
    if (lines.size() > 1000)
        lines.erase(lines.begin(), lines.begin() + (lines.size() - 1000));
}

void CCmlMenuWeb::PulseConsole(bool bShown)
{
    CConsole* pConsole = CLocalGUI::GetSingleton().GetConsole();
    if (!pConsole)
        return;

    pConsole->SetCmlHidden(true);

    CmlConsoleWindow& conWin = CmlConsoleWindow::Get();
    conWin.Pulse();
    if (conWin.IsOpen() && pConsole->IsVisible())
    {
        pConsole->SetVisible(false);
        conWin.Focus();
    }

    const bool bOpen = pConsole->IsVisible();
    if (bOpen && pConsole->IsInputActive())
        pConsole->DeactivateInput();
    if (bOpen && !m_bConsoleWasOpen)
    {
        if (m_pElement)
            m_pElement->Activate();
        if (m_pView)
            m_pView->Focus(true);
    }
    m_bConsoleWasOpen = bOpen;

    if (const CEntryHistory* pHistory = pConsole->GetInputHistory(); m_bReady && pHistory && pHistory->GetRevision() != m_uiSentHistory)
    {
        m_uiSentHistory = pHistory->GetRevision();
        std::vector<SString> entries = pHistory->GetOldestFirst();
        SString              strArray = "[";
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (i)
                strArray += ",";
            strArray += JsString(entries[i]);
        }
        strArray += "]";
        Run("if(window.cmMenu)window.cmMenu.history(" + strArray + ");");
        conWin.SetHistory(std::move(entries));
    }

    if (!m_PendingLines.empty())
    {
        SString strArray = "[";
        for (size_t i = 0; i < m_PendingLines.size(); ++i)
        {
            if (i)
                strArray += ",";
            strArray += JsString(m_PendingLines[i]);
        }
        strArray += "]";
        m_PendingLines.clear();
        Run("if(window.cmMenu)window.cmMenu.lines(" + strArray + ");");
    }

    if (!m_PendingChat.empty())
    {
        SString strArray = "[";
        for (size_t i = 0; i < m_PendingChat.size(); ++i)
        {
            if (i)
                strArray += ",";
            strArray += JsString(m_PendingChat[i]);
        }
        strArray += "]";
        m_PendingChat.clear();
        Run("if(window.cmMenu&&window.cmMenu.chat)window.cmMenu.chat(" + strArray + ");");
    }

    SString strConsole = SString("{\"open\":%s,\"input\":", bOpen ? "true" : "false") + JsString(bOpen ? pConsole->GetInputText() : SString()) + "}";
    if (strConsole != m_strSentConsole)
    {
        m_strSentConsole = strConsole;
        Run("if(window.cmMenu)window.cmMenu.console(" + strConsole + ");");
    }
}

bool CCmlMenuWeb::SystemCursorVisible()
{
    if (!SystemCursor())
        return false;
    CURSORINFO ci = {sizeof(ci)};
    return GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor;
}

void CCmlMenuWeb::ApplyCursor()
{
    if (!ms_pInstance || !ms_pInstance->m_bSysCursor)
        return;
    static const HCURSOR hArrow = LoadCursor(nullptr, IDC_ARROW);
    static const HCURSOR hHand = LoadCursor(nullptr, IDC_HAND);
    static const HCURSOR hBeam = LoadCursor(nullptr, IDC_IBEAM);
    const unsigned char  uc = ms_pInstance->m_ucCursor;
    const HCURSOR        h = uc == 2 ? hHand : uc == 3 ? hBeam : hArrow;
    if (GetCursor() != h)
        SetCursor(h);
}

void CCmlMenuWeb::Pulse(bool bMenuVisible, float fAlpha, const SString& strState)
{
    if (!m_pView && !TryCreate())
        return;

    if (!m_pElement)
        return;

    CCmlAccount::Pulse(bMenuVisible && m_bReady);

    if (m_bListPending || m_bLivePending || m_bLogosPending)
    {
        if (CNetHTTPDownloadManagerInterface* pHTTP = g_pCore->GetNetwork()->GetHTTPDownloadManager(EDownloadMode::CORE_ASE_LIST))
            pHTTP->ProcessQueuedFiles();
    }

    CConsole*  pConsole = CLocalGUI::GetSingleton().GetConsole();
    const bool bConsoleOpen = m_bReady && pConsole && pConsole->IsVisible();
    const bool bShow = m_bReady && (bMenuVisible || bConsoleOpen || HasOverlay());
    const bool bInteractive = bMenuVisible || bConsoleOpen || m_bDialog || m_bNick;
    if (bInteractive != m_bInteractive || bShow != m_bShown)
    {
        m_bInteractive = bInteractive;
        m_pElement->SetEnabled(bInteractive);
    }

    if (bShow != m_bShown)
    {
        m_bShown = bShow;
        m_pElement->SetVisible(bShow);
        if (bShow)
        {
            m_ulPauseAt = 0;
            m_pView->SetRenderingPaused(false);
            m_pElement->MoveToBack();
        }
        else
            m_ulPauseAt = GetTickCount32() + 250 | 1;
        m_pView->Focus(bShow);
    }
    else if (!bShow && m_ulPauseAt && GetTickCount32() >= m_ulPauseAt)
    {
        m_ulPauseAt = 0;
        m_pView->SetRenderingPaused(true);
    }

    if (bInteractive != m_pElement->IsAlwaysOnTop())
    {
        m_pElement->SetAlwaysOnTop(bInteractive);
        if (!bInteractive)
            m_pElement->MoveToBack();
    }

    if (bShow)
        m_pElement->SetAlpha(bMenuVisible ? Clamp(0.0f, fAlpha, 1.0f) : 1.0f);

    {
        CVideoModeManagerInterface* pVideo = GetVideoModeManager();
        const bool bNotExclusive = pVideo && (pVideo->IsDisplayModeWindowed() || pVideo->IsDisplayModeFullScreenWindow());
        const bool bWant = bShow && bInteractive && bNotExclusive && GetForegroundWindow() == g_pCore->GetHookedWindow() && CLocalGUI::GetSingleton().InputGoesToGUI();
        if (bWant != m_bSysCursor)
        {
            m_bSysCursor = bWant;
            for (int i = 0; i < 16; i++)
                if (bWant ? ShowCursor(TRUE) >= 0 : ShowCursor(FALSE) < 0)
                    break;
        }
        if (m_bSysCursor)
        {
            CURSORINFO ci = {sizeof(ci)};
            if (GetCursorInfo(&ci) && !(ci.flags & CURSOR_SHOWING))
                for (int i = 0; i < 16; i++)
                    if (ShowCursor(TRUE) >= 0)
                        break;
        }
        ApplyCursor();
    }

    if (!m_bReady)
        return;

    if (m_bTransfer && m_strTransfer != m_strTransferSent)
    {
        m_strTransferSent = m_strTransfer;
        Run("if(window.cmMenu&&window.cmMenu.transfer)window.cmMenu.transfer(" + m_strTransfer + ");");
    }

    PulseConsole(bShow);
    PulseProbe();
    CCmlSettings::Pulse();

    SString strAccount, strAvatarPath, strAvatarData;
    if (CCmlAccount::TakeOverview(strAccount))
        Run("if(window.cmMenu&&window.cmMenu.account)window.cmMenu.account(" + (strAccount == "null" ? strAccount : JsString(strAccount)) + ");");
    if (CCmlAccount::TakeAvatar(strAvatarPath, strAvatarData))
        Run("if(window.cmMenu&&window.cmMenu.avatar)window.cmMenu.avatar(" + JsString(strAvatarPath) + "," + JsString(strAvatarData) + ");");

    SString strFull = strState;
    if (strFull.EndsWith("}"))
        strFull = strFull.Left(strFull.length() - 1) + SString(",\"menu\":%s}", bMenuVisible ? "true" : "false");
    if (strFull != m_strSentState)
    {
        m_strSentState = strFull;
        Run("if(window.cmMenu)window.cmMenu.set(" + strFull + ");");
    }

    if (bMenuVisible && m_pMenu && m_pMenu->GetIsIngame())
    {
        const unsigned long ulNow = GetTickCount32();
        if (ulNow >= m_ulNextStats)
        {
            m_ulNextStats = ulNow + 1000;
            const int iPing = g_pCore->GetNetwork() ? g_pCore->GetNetwork()->GetPing() : -1;
            const int iFps = g_pCore->GetGame() ? static_cast<int>(g_pCore->GetGame()->GetFPS() + 0.5f) : -1;
            SString   strStats("{\"ping\":%d,\"fps\":%d}", iPing, iFps);
            if (strStats != m_strSentStats)
            {
                m_strSentStats = strStats;
                Run("if(window.cmMenu)window.cmMenu.stats(" + strStats + ");");
            }
        }
    }
}

void CCmlMenuWeb::FetchServers(bool bLiveOnly)
{
    CNetHTTPDownloadManagerInterface* pHTTP = g_pCore->GetNetwork() ? g_pCore->GetNetwork()->GetHTTPDownloadManager(EDownloadMode::CORE_ASE_LIST) : nullptr;
    if (!pHTTP)
        return;

    SHttpRequestOptions options;
    options.uiConnectionAttempts = 2;
    options.uiConnectTimeoutMs = 8000;

    if (!bLiveOnly && !m_bListPending && pHTTP->QueueFile(CML_LIST_URL, nullptr, this, &CCmlMenuWeb::StaticListDone, options))
        m_bListPending = true;
    if (!m_bLivePending && pHTTP->QueueFile(CML_LIVE_URL, nullptr, this, &CCmlMenuWeb::StaticLiveDone, options))
        m_bLivePending = true;
    if (!bLiveOnly && !m_bLogosPending && pHTTP->QueueFile(CML_LOGOS_URL, nullptr, this, &CCmlMenuWeb::StaticLogosDone, options))
        m_bLogosPending = true;
}

void CCmlMenuWeb::StaticLogosDone(const SHttpDownloadResult& result)
{
    CCmlMenuWeb* pSelf = static_cast<CCmlMenuWeb*>(result.pObj);
    if (!pSelf || pSelf != ms_pInstance)
        return;
    pSelf->m_bLogosPending = false;
    if (!result.bSuccess || !result.pData || result.dataSize < 2 || result.dataSize > 512 * 1024 || result.pData[0] != '{')
        return;
    pSelf->Run("if(window.cmMenu&&window.cmMenu.logos)window.cmMenu.logos(" + JsString(SString(std::string(result.pData, result.dataSize))) + ");");
}

void CCmlMenuWeb::StaticListDone(const SHttpDownloadResult& result)
{
    CCmlMenuWeb* pSelf = static_cast<CCmlMenuWeb*>(result.pObj);
    if (!pSelf || pSelf != ms_pInstance)
        return;
    pSelf->m_bListPending = false;
    if (!result.bSuccess || !result.pData || result.dataSize < 2 || result.dataSize > 8 * 1024 * 1024 || result.pData[0] != '{')
    {
        pSelf->Run("if(window.cmMenu)window.cmMenu.serversError();");
        return;
    }
    pSelf->Run("if(window.cmMenu)window.cmMenu.servers(" + JsString(SString(std::string(result.pData, result.dataSize))) + ");");
}

void CCmlMenuWeb::StaticLiveDone(const SHttpDownloadResult& result)
{
    CCmlMenuWeb* pSelf = static_cast<CCmlMenuWeb*>(result.pObj);
    if (!pSelf || pSelf != ms_pInstance)
        return;
    pSelf->m_bLivePending = false;
    if (!result.bSuccess || !result.pData || result.dataSize < 2 || result.dataSize > 8 * 1024 * 1024 || result.pData[0] != '{')
        return;
    pSelf->Run("if(window.cmMenu)window.cmMenu.live(" + JsString(SString(std::string(result.pData, result.dataSize))) + ");");
}

void CCmlMenuWeb::Events_OnLoadingFailed(const SString& strURL, int errorCode, const SString& errorDescription)
{
    WriteDebugEvent(SString("CCmlMenuWeb: loading failed %s (%d)", *strURL, errorCode));
}

void CCmlMenuWeb::Events_OnTriggerEvent(const SString& strEventName, const std::vector<std::string>& arguments)
{
    if (strEventName != "cm:menu" || arguments.empty() || arguments[0].size() > 32)
        return;

    const SString strAction = arguments[0];
    const SString strRaw = arguments.size() > 1 ? SString(arguments[1]) : SString();
    const SString strArg = strRaw.Left(64);
    if (strAction == "con_detach")
    {
        if (CConsole* pConsole = CLocalGUI::GetSingleton().GetConsole())
            pConsole->SetVisible(false);
        CmlConsoleWindow::Get().Open();
        return;
    }
    if (strAction == "cmd")
    {
        if (strRaw.length() > 255 || strRaw.find_first_of("\r\n") != SString::npos)
            return;
        if (CConsole* pConsole = CLocalGUI::GetSingleton().GetConsole())
            pConsole->ExecuteCmlInput(strRaw);
        return;
    }
    if (strAction == "clip")
    {
        if (!strRaw.empty() && strRaw.length() <= 256 * 1024)
            CmlClipboardSet(strRaw);
        return;
    }
    if (strAction == "bench_get")
    {
        Run("if(window.cmSettings&&window.cmSettings.bench)window.cmSettings.bench(" + SString(CCmlFrameProf::ResultsJson()) + ");");
        return;
    }
    if (strAction == "bench_start")
    {
        if (CCore::GetSingleton().IsConnected() && CCmlFrameProf::Start(10) && m_pMenu)
            m_pMenu->CmlAction("resume", "");
        Run("if(window.cmSettings&&window.cmSettings.bench)window.cmSettings.bench(" + SString(CCmlFrameProf::ResultsJson()) + ");");
        return;
    }
    if (strAction == "set_get")
    {
        Run("if(window.cmMenu)window.cmMenu.settings(" + CCmlSettings::Json() + ");");
        return;
    }
    if (strAction == "set")
    {
        SString strKey, strValue, strError;
        if (strRaw.length() > 200 || !strRaw.Split("=", &strKey, &strValue) || strKey.length() > 32)
            return;
        const bool bOk = CCmlSettings::Set(strKey, strValue, strError);
        Run("if(window.cmMenu)window.cmMenu.settingsResult(" + JsString(strKey) + "," + (bOk ? "true" : "false") + "," + JsString(strError) + "," +
            CCmlSettings::Json() + ");");
        return;
    }
    if (strAction == "binds_get")
    {
        Run("if(window.cmSettings&&window.cmSettings.binds)window.cmSettings.binds(" + CCmlSettings::BindsJson() + ",true,\"\");");
        return;
    }
    if (strAction == "bind")
    {
        if (strRaw.length() > 600)
            return;
        std::vector<SString> parts;
        strRaw.Split("\n", parts);
        if (parts.size() != 4)
            return;
        SString strError;
        const bool bOk = CCmlSettings::BindApply(parts[0], parts[3], atoi(parts[1]), parts[2], strError);
        Run("if(window.cmSettings&&window.cmSettings.binds)window.cmSettings.binds(" + CCmlSettings::BindsJson() + "," + (bOk ? "true" : "false") + "," + JsString(strError) + ");");
        return;
    }
    if (strAction == "restart")
    {
        CCmlSettings::Restart();
        return;
    }
    if (strAction == "paste")
    {
        Run("if(window.cmMenu)window.cmMenu.paste(" + JsString(CmlClipboardGet().Left(16000)) + ");");
        return;
    }
    if (strAction == "ready")
    {
        m_bReady = true;
        m_strSentState = "";
        m_strSentConsole = "";
        m_uiSentHistory = 0;
        m_strTransferSent = "";
        SendOverlays();
        return;
    }
    if (strAction == "dlg_btn")
    {
        if (!m_bDialog)
            return;
        if (m_bDlgConsent)
        {
            m_bDlgConsent = false;
            CVARS_SET("discord_rpc_share_data", strArg == "yes");
        }
        const unsigned int uiGen = m_uiDialogGen;
        GUI_CALLBACK*      pHandler = m_pDialogHandler;
        m_pDialogHandler = nullptr;
        if (pHandler)
        {
            (*pHandler)(nullptr);
            delete pHandler;
        }
        if (uiGen == m_uiDialogGen)
            HideDialog();
        return;
    }
    if (strAction == "pw_join")
    {
        if (!m_bPw)
            return;
        const SString strPass = strRaw.Left(65);
        if (strPass.empty() || strPass.length() > 64)
            return;
        for (unsigned char c : strPass)
            if (c < 0x20 || c == 0x7F)
                return;
        const SString        strHost = m_strPwHost;
        const unsigned short usPort = m_usPwPort;
        HidePassword();
        std::string strNick;
        CVARS_GET("nick", strNick);
        CCore::GetSingleton().GetConnectManager()->Connect(strHost, usPort, strNick.c_str(), strPass);
        return;
    }
    if (strAction == "pw_cancel")
    {
        HidePassword();
        return;
    }
    if (strAction == "nick_done")
    {
        m_bNick = false;
        Run("if(window.cmMenu&&window.cmMenu.nick)window.cmMenu.nick(null);");
        return;
    }
    if (strAction == "servers")
    {
        FetchServers(false);
        return;
    }
    if (strAction == "acct_login")
    {
        CCmlAccount::Login();
        return;
    }
    if (strAction == "acct_refresh")
    {
        CCmlAccount::Refresh();
        return;
    }
    if (strAction == "acct_avatar")
    {
        CCmlAccount::RequestAvatar(strArg);
        return;
    }
    if (strAction == "acct_uid")
    {
        CCmlAccount::SetSyncUid(strArg);
        return;
    }
    if (strAction == "acct_push")
    {
        std::vector<SString> f;
        strRaw.Left(300).Split("\t", f);
        if (f.size() == 5 && (f[0] == "fav" || f[0] == "recent"))
            CCmlAccount::ServerOp(f[0], f[1], f[2].Left(80), true, f[3], static_cast<unsigned int>(strtoul(f[4], nullptr, 10)), false);
        return;
    }
    if (strAction == "probe")
    {
        if (strRaw.length() <= 160000)
            StartProbe(strRaw, false);
        return;
    }
    if (strAction == "probe_one")
    {
        if (strRaw.length() <= 21)
            StartProbe(strRaw, true);
        return;
    }
    if (strAction == "live")
    {
        FetchServers(true);
        return;
    }

    if (m_pMenu)
        m_pMenu->CmlAction(strAction, strAction == "lists_set" ? strRaw.Left(8000) : strAction == "list_filter" ? strRaw.Left(260) : (strAction == "connect" || strAction == "fav" || strAction == "manual_set" || strAction == "manual_del" || strAction == "recent_fix") ? strRaw.Left(200) : strArg);
}

bool CCmlMenuWeb::Events_OnResourcePathCheck(SString& strURL)
{
    SString strRel = strURL;
    strRel = strRel.Replace("\\", "/");
    if (strRel.empty() || strRel.size() > 200 || strRel.Contains("..") || strRel.Contains(":") || strRel.BeginsWith("/"))
        return false;

    for (char c : strRel)
    {
        if (!(isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '.' || c == '-' || c == '_'))
            return false;
    }

    SString strFull = PathJoin(BaseDir(), strRel).Replace("\\", "/");
    if (!FileExists(strFull))
        return false;

    strURL = strFull;
    return true;
}

bool CCmlMenuWeb::Events_OnResourceFileCheck(const SString& strURL, CBuffer& outFileData)
{
    SString strBase = BaseDir();
    if (!strBase.EndsWith("/"))
        strBase += "/";

    SString strPath = PathConform(strURL).Replace("\\", "/");
    if (!strPath.BeginsWithI(strBase) || strPath.Contains("..") || !FileExists(strPath))
        return false;

    return outFileData.LoadFromFile(strPath);
}
