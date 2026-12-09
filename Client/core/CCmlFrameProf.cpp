#include "StdInc.h"
#include "CCmlFrameProf.h"
#include "CCmlMenuWeb.h"
#include <algorithm>
#include <unordered_map>

namespace CCmlFrameProf
{
    volatile bool g_bActive = false;
    int           g_iD3DDepth = 0;
    DWORD         g_dwMainThread = 0;
}

namespace
{
    using namespace CCmlFrameProf;

    constexpr int    MAX_DEPTH = 64;
    constexpr int    MAX_TAGS = 512;
    constexpr int    MAX_RUNS = 5;
    constexpr int    LUA_KINDS = 4;
    constexpr size_t MAX_FRAMES = 20000;

    struct SStackEntry
    {
        int       iSection;
        int       iTag;
        long long llStart;
    };

    struct SFrame
    {
        float fTotal;
        float fParts[SECTION_COUNT];
    };

    SStackEntry                          g_Stack[MAX_DEPTH];
    int                                  g_iDepth = 0;
    long long                            g_llFrameAcc[SECTION_COUNT] = {};
    long long                            g_llTagAcc[MAX_TAGS][LUA_KINDS] = {};
    std::vector<std::string>             g_TagNames;
    std::unordered_map<std::string, int> g_TagMap;
    std::vector<SFrame>                  g_Frames;
    std::vector<std::string>             g_Runs;
    long long                            g_llFreq = 0;
    long long                            g_llLastFrame = 0;
    long long                            g_llArmAt = 0;
    long long                            g_llStopAt = 0;
    long long                            g_llDuration = 0;
    long long                            g_llStartedAt = 0;
    bool                                 g_bArmed = false;
    bool                                 g_bStartNote = false;
    bool                                 g_bDoneNote = false;
    std::string                          g_strLastText;
    unsigned long long                   g_ullD3DTicks[SECTION_COUNT + 1][D3D_KIND_COUNT] = {};
    unsigned long long                   g_ullD3DCount[SECTION_COUNT + 1][D3D_KIND_COUNT] = {};
    unsigned long long                   g_ullTscStart = 0;
    unsigned long long                   g_ullTscEnd = 0;
    volatile unsigned long long          g_ullCalibSink = 0;

    inline long long Now()
    {
        LARGE_INTEGER li;
        QueryPerformanceCounter(&li);
        return li.QuadPart;
    }

    inline long long Freq()
    {
        if (!g_llFreq)
        {
            LARGE_INTEGER li;
            QueryPerformanceFrequency(&li);
            g_llFreq = li.QuadPart;
        }
        return g_llFreq;
    }

    inline int LuaKind(int iSection)
    {
        switch (iSection)
        {
            case LUA_RENDER:
                return 0;
            case LUA_EVENT:
                return 1;
            case LUA_TIMER:
                return 2;
            case LUA_GC:
                return 3;
        }
        return -1;
    }

    inline void Charge(const SStackEntry& e, long long llTicks)
    {
        g_llFrameAcc[e.iSection] += llTicks;
        const int iKind = LuaKind(e.iSection);
        if (iKind >= 0 && e.iTag >= 0 && e.iTag < MAX_TAGS)
            g_llTagAcc[e.iTag][iKind] += llTicks;
    }

    std::string Num(double d, int iDigits)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.*f", iDigits, d);
        return buf;
    }

    std::string JsonEsc(const std::string& s)
    {
        std::string o;
        o.reserve(s.size() + 2);
        for (unsigned char c : s)
        {
            if (c == '"' || c == '\\')
            {
                o += '\\';
                o += (char)c;
            }
            else if (c < 0x20)
                o += ' ';
            else
                o += (char)c;
        }
        return o;
    }

    const char* const PART_KEYS[SECTION_COUNT] = {"lua_render", "lua_event", "lua_timer", "lua_gc",    "mta",      "dx",        "cef",       "present", "limit",
                                                  "gta_world",  "gta_phys",  "gta_stream", "gta_audio", "gta_vis", "gta_prep", "gta_scene", "gta_fx", "gta_2d"};
    const char* const PART_TEXT[SECTION_COUNT] = {"Lua: eventy renderu",
                                                  "Lua: inne eventy",
                                                  "Lua: timery",
                                                  "Lua: sprzatanie pamieci",
                                                  "MTA: elementy, siec, streamer",
                                                  "Rysowanie dx i GUI",
                                                  "Przegladarki CEF",
                                                  "Oddanie klatki karcie",
                                                  "Limit FPS",
                                                  "GTA: logika swiata",
                                                  "GTA: fizyka, pojazdy i pedy",
                                                  "GTA: wczytywanie modeli",
                                                  "GTA: dzwiek",
                                                  "GTA: wybor widocznych obiektow",
                                                  "GTA: cienie, lustra, przygotowanie",
                                                  "GTA: rysowanie swiata",
                                                  "GTA: efekty i czasteczki",
                                                  "GTA: HUD, radar i napisy"};

    double ScopeCostTicks()
    {
        unsigned long long ullBest = ~0ULL;
        for (int r = 0; r < 8; r++)
        {
            const unsigned long long t0 = __rdtsc();
            for (int i = 0; i < 1024; i++)
            {
                const unsigned long long a = __rdtsc();
                g_ullCalibSink += __rdtsc() - a;
            }
            ullBest = std::min(ullBest, __rdtsc() - t0);
        }
        return (double)ullBest / 1024.0;
    }

    void Finish()
    {
        const double dMs = 1000.0 / (double)Freq();
        const size_t n = g_Frames.size();
        if (n < 10)
        {
            g_Frames.clear();
            return;
        }

        double dSumTotal = 0, dParts[SECTION_COUNT] = {};
        size_t uiWorst = 0;
        for (size_t i = 0; i < n; i++)
        {
            dSumTotal += g_Frames[i].fTotal;
            for (int s = 0; s < SECTION_COUNT; s++)
                dParts[s] += g_Frames[i].fParts[s];
            if (g_Frames[i].fTotal > g_Frames[uiWorst].fTotal)
                uiWorst = i;
        }
        const double dAvg = dSumTotal / n;
        double       dMeasured = 0;
        for (int s = 0; s < SECTION_COUNT; s++)
            dMeasured += dParts[s] / n;
        const double dGta = std::max(0.0, dAvg - dMeasured);

        std::vector<float> sorted;
        sorted.reserve(n);
        for (const SFrame& f : g_Frames)
            sorted.push_back(f.fTotal);
        std::sort(sorted.begin(), sorted.end());
        const float  fMedian = sorted[n / 2];
        const float  fP99 = sorted[std::min(n - 1, (size_t)(n * 0.99))];
        const double dSeconds = (double)g_llDuration * dMs / 1000.0;
        size_t       uiSpikes = 0;
        for (float f : sorted)
            if (f > fMedian * 2.0f && f > fMedian + 8.0f)
                uiSpikes++;

        const SFrame& w = g_Frames[uiWorst];
        double        dWorstMeasured = 0;
        for (int s = 0; s < SECTION_COUNT; s++)
            dWorstMeasured += w.fParts[s];

        struct STagRow
        {
            int    iTag;
            double d[LUA_KINDS];
            double dSum;
        };
        std::vector<STagRow> tags;
        for (int t = 0; t < (int)g_TagNames.size() && t < MAX_TAGS; t++)
        {
            if (g_TagNames[t].empty() || g_TagNames[t] == "?")
                continue;
            STagRow r{t, {}, 0};
            for (int k = 0; k < LUA_KINDS; k++)
            {
                r.d[k] = g_llTagAcc[t][k] * dMs / n;
                r.dSum += r.d[k];
            }
            if (r.dSum > 0.0005)
                tags.push_back(r);
        }
        std::sort(tags.begin(), tags.end(), [](const STagRow& a, const STagRow& b) { return a.dSum > b.dSum; });
        if (tags.size() > 25)
            tags.resize(25);

        SYSTEMTIME st;
        GetLocalTime(&st);
        char szWhen[32];
        snprintf(szWhen, sizeof(szWhen), "%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

        std::string j = "{\"when\":\"";
        j += szWhen;
        j += "\",\"sec\":" + Num(dSeconds, 1);
        j += ",\"frames\":" + std::to_string(n);
        j += ",\"fps\":" + Num(n / std::max(0.001, dSeconds), 1);
        j += ",\"ms\":" + Num(dAvg, 3);
        j += ",\"low\":" + Num(fP99 > 0 ? 1000.0 / fP99 : 0, 1);
        j += ",\"worst\":" + Num(w.fTotal, 2);
        j += ",\"spikes\":" + std::to_string(uiSpikes);
        j += ",\"parts\":[{\"k\":\"gta\",\"ms\":" + Num(dGta, 3) + ",\"w\":" + Num(std::max(0.0, w.fTotal - dWorstMeasured), 2) + "}";
        for (int s = 0; s < SECTION_COUNT; s++)
            j += ",{\"k\":\"" + std::string(PART_KEYS[s]) + "\",\"ms\":" + Num(dParts[s] / n, 3) + ",\"w\":" + Num(w.fParts[s], 2) + "}";
        const double dTscMs = g_ullTscEnd > g_ullTscStart ? (double)g_llDuration * dMs / (double)(g_ullTscEnd - g_ullTscStart) : 0.0;
        unsigned long long ullScopes = 0;
        double             dD3DAll = 0, dDrawAll = 0, dCallAll = 0;
        for (int s = 0; s <= SECTION_COUNT; s++)
        {
            for (int k = 0; k < D3D_KIND_COUNT; k++)
                ullScopes += g_ullD3DCount[s][k];
            dD3DAll += g_ullD3DTicks[s][D3D_CALL] * dTscMs / n;
            dDrawAll += (double)g_ullD3DCount[s][D3D_DRAW] / n;
            dCallAll += (double)g_ullD3DCount[s][D3D_CALL] / n;
        }
        double dShMs = 0, dShDraws = 0;
        for (int s = 0; s <= SECTION_COUNT; s++)
        {
            dShMs += g_ullD3DTicks[s][D3D_SHADER] * dTscMs / n;
            dShDraws += (double)g_ullD3DCount[s][D3D_SHADER] / n;
        }
        const double dOverhead = ScopeCostTicks() * dTscMs * (double)ullScopes / n;
        struct SD3DRow
        {
            int    iSec;
            double dMs, dDraws, dDrawMs, dPart;
        };
        std::vector<SD3DRow> d3d;
        for (int s = 0; s <= SECTION_COUNT; s++)
        {
            SD3DRow r{s, g_ullD3DTicks[s][D3D_CALL] * dTscMs / n, (double)g_ullD3DCount[s][D3D_DRAW] / n, g_ullD3DTicks[s][D3D_DRAW] * dTscMs / n,
                      s < SECTION_COUNT ? dParts[s] / n : dGta};
            if (r.dMs >= 0.005 || r.dDraws >= 0.5)
                d3d.push_back(r);
        }
        std::sort(d3d.begin(), d3d.end(), [](const SD3DRow& a, const SD3DRow& b) { return a.dMs > b.dMs; });

        j += "],\"d3d\":{\"ms\":" + Num(dD3DAll, 3) + ",\"calls\":" + Num(dCallAll, 0) + ",\"draws\":" + Num(dDrawAll, 0) + ",\"shms\":" + Num(dShMs, 3) +
             ",\"shd\":" + Num(dShDraws, 0) + ",\"ovh\":" + Num(dOverhead, 3) + ",\"parts\":[";
        for (size_t i = 0; i < d3d.size(); i++)
        {
            if (i)
                j += ",";
            j += "{\"k\":\"" + std::string(d3d[i].iSec < SECTION_COUNT ? PART_KEYS[d3d[i].iSec] : "gta") + "\",\"ms\":" + Num(d3d[i].dMs, 3) +
                 ",\"d\":" + Num(d3d[i].dDraws, 0) + ",\"dms\":" + Num(d3d[i].dDrawMs, 3) + ",\"of\":" + Num(d3d[i].dPart, 3) + "}";
        }
        j += "]},\"res\":[";
        for (size_t i = 0; i < tags.size(); i++)
        {
            const STagRow& r = tags[i];
            if (i)
                j += ",";
            j += "{\"n\":\"" + JsonEsc(g_TagNames[r.iTag]) + "\",\"ms\":" + Num(r.dSum, 3) + ",\"r\":" + Num(r.d[0], 3) + ",\"e\":" + Num(r.d[1], 3) +
                 ",\"t\":" + Num(r.d[2], 3) + ",\"gc\":" + Num(r.d[3], 3) + "}";
        }
        j += "]}";

        g_Runs.insert(g_Runs.begin(), j);
        if (g_Runs.size() > MAX_RUNS)
            g_Runs.resize(MAX_RUNS);

        std::string t = SString("POMIAR KLATKI %s, %.1f s, klatek %u\r\n", szWhen, dSeconds, (unsigned)n);
        t += SString("srednio %.1f FPS (%.2f ms), 1%% najgorszych %.1f FPS, najgorsza klatka %.1f ms, przyciec %u\r\n", n / std::max(0.001, dSeconds), dAvg,
                     fP99 > 0 ? 1000.0 / fP99 : 0, w.fTotal, (unsigned)uiSpikes);
        t += SString("  %-34s %7.3f ms  (najgorsza %6.2f)\r\n", "GTA: pozostale", dGta, std::max(0.0, w.fTotal - dWorstMeasured));
        for (int s = 0; s < SECTION_COUNT; s++)
            t += SString("  %-34s %7.3f ms  (najgorsza %6.2f)\r\n", PART_TEXT[s], dParts[s] / n, w.fParts[s]);
        if (!tags.empty())
            t += "zasoby Lua (ms na klatke: razem, render, eventy, timery, pamiec)\r\n";
        for (const STagRow& r : tags)
            t += SString("  %-28s %7.3f %7.3f %7.3f %7.3f %7.3f\r\n", g_TagNames[r.iTag].c_str(), r.dSum, r.d[0], r.d[1], r.d[2], r.d[3]);
        t += "karta graficzna, czas w wywolaniach D3D i DXVK (ms na klatke, w tym samo rysowanie, rysowan na klatke, udzial w czesci)\r\n";
        for (const SD3DRow& r : d3d)
            t += SString("  %-34s %7.3f ms  %7.3f ms  %6.0f  %3.0f%%\r\n", r.iSec < SECTION_COUNT ? PART_TEXT[r.iSec] : "GTA: pozostale", r.dMs, r.dDrawMs, r.dDraws,
                         r.dPart > 0 ? std::min(100.0, r.dMs / r.dPart * 100.0) : 0.0);
        t += SString("  razem %.3f ms, wywolan %.0f, rysowan %.0f na klatke\r\n", dD3DAll, dCallAll, dDrawAll);
        t += SString("  shadery MTA na obiektach %.3f ms, rysowan z shaderem %.0f na klatke\r\n", dShMs, dShDraws);
        t += SString("  narzut samego pomiaru okolo %.3f ms na klatke\r\n", dOverhead);
        t += "\r\n";
        g_strLastText = t;

        g_Frames.clear();
        g_Frames.shrink_to_fit();
    }
}

namespace CCmlFrameProf
{
    void Begin(int iSection, int iTag)
    {
        if (!g_bActive || iSection < 0 || iSection >= SECTION_COUNT)
            return;
        const long long t = Now();
        if (g_iDepth > 0)
        {
            SStackEntry& top = g_Stack[g_iDepth - 1];
            Charge(top, t - top.llStart);
        }
        if (g_iDepth < MAX_DEPTH)
            g_Stack[g_iDepth] = {iSection, iTag, t};
        g_iDepth++;
    }

    void End()
    {
        if (!g_bActive)
        {
            g_iDepth = 0;
            return;
        }
        if (g_iDepth <= 0)
            return;
        const long long t = Now();
        g_iDepth--;
        if (g_iDepth < MAX_DEPTH)
            Charge(g_Stack[g_iDepth], t - g_Stack[g_iDepth].llStart);
        if (g_iDepth > 0 && g_iDepth <= MAX_DEPTH)
            g_Stack[g_iDepth - 1].llStart = t;
    }

    int Tag(const char* szName)
    {
        std::string strName = szName ? szName : "?";
        auto        it = g_TagMap.find(strName);
        if (it != g_TagMap.end())
            return it->second;
        if ((int)g_TagNames.size() >= MAX_TAGS)
            return MAX_TAGS - 1;
        const int iTag = (int)g_TagNames.size();
        g_TagNames.push_back(strName);
        g_TagMap.emplace(strName, iTag);
        return iTag;
    }

    void FrameEnd()
    {
        if (!g_bActive && !g_bArmed)
            return;

        const long long t = Now();
        if (g_bArmed && t >= g_llArmAt)
        {
            g_bArmed = false;
            g_bActive = true;
            g_iDepth = 0;
            memset(g_llFrameAcc, 0, sizeof(g_llFrameAcc));
            memset(g_llTagAcc, 0, sizeof(g_llTagAcc));
            memset(g_ullD3DTicks, 0, sizeof(g_ullD3DTicks));
            memset(g_ullD3DCount, 0, sizeof(g_ullD3DCount));
            g_dwMainThread = GetCurrentThreadId();
            g_ullTscStart = __rdtsc();
            g_Frames.clear();
            g_Frames.reserve(4096);
            g_llStartedAt = t;
            g_llLastFrame = t;
            g_llStopAt = t + g_llDuration;
            return;
        }
        if (!g_bActive)
            return;

        const double dMs = 1000.0 / (double)Freq();
        if (g_Frames.size() < MAX_FRAMES)
        {
            SFrame f;
            f.fTotal = (float)((t - g_llLastFrame) * dMs);
            for (int s = 0; s < SECTION_COUNT; s++)
                f.fParts[s] = (float)(g_llFrameAcc[s] * dMs);
            g_Frames.push_back(f);
        }
        memset(g_llFrameAcc, 0, sizeof(g_llFrameAcc));
        g_llLastFrame = t;
        g_iDepth = 0;

        if (t >= g_llStopAt)
        {
            g_bActive = false;
            g_ullTscEnd = __rdtsc();
            g_llDuration = t - g_llStartedAt;
            Finish();
            g_bDoneNote = true;
        }
    }

    bool Start(int iSeconds)
    {
        if (g_bActive || g_bArmed || iSeconds < 3 || iSeconds > 60)
            return false;
        const long long t = Now();
        g_llArmAt = t + Freq();
        g_llDuration = Freq() * iSeconds;
        g_bArmed = true;
        g_bStartNote = true;
        return true;
    }

    bool IsRunning() { return g_bActive || g_bArmed; }

    void D3DAdd(int iKind, unsigned long long ullTicks)
    {
        if (!g_bActive || iKind < 0 || iKind >= D3D_KIND_COUNT)
            return;
        const int iSec = g_iDepth > 0 ? g_Stack[std::min(g_iDepth, MAX_DEPTH) - 1].iSection : SECTION_COUNT;
        g_ullD3DTicks[iSec][iKind] += ullTicks;
        g_ullD3DCount[iSec][iKind]++;
    }

    void Pulse()
    {
        if (g_bStartNote)
        {
            g_bStartNote = false;
            CCore::GetSingleton().ChatEchoColor("Pomiar klatki trwa 10 sekund. Stój w miejscu i nie ruszaj kamerą.", 200, 200, 200);
        }
        if (g_bDoneNote)
        {
            g_bDoneNote = false;
            if (!g_strLastText.empty())
            {
                const SString strPath = CalcMTASAPath("MTA\\logs\\cml_benchmark.txt");
                FILE*         f = _wfopen(FromUTF8(strPath), L"ab");
                if (f)
                {
                    fwrite(g_strLastText.data(), 1, g_strLastText.size(), f);
                    fclose(f);
                }
            }
            CCmlMenuWeb::PushBench();
            CCore::GetSingleton().ChatEchoColor(g_Runs.empty() ? "Pomiar klatki nie zebrał danych. Spróbuj jeszcze raz."
                                                                : "Pomiar klatki gotowy. Wyniki są w Ustawieniach, w zakładce Benchmark.",
                                                200, 200, 200);
        }
    }

    std::string ResultsJson()
    {
        std::string j = "{\"running\":";
        j += IsRunning() ? "true" : "false";
        j += ",\"connected\":";
        j += CCore::GetSingleton().IsConnected() ? "true" : "false";
        j += ",\"runs\":[";
        for (size_t i = 0; i < g_Runs.size(); i++)
        {
            if (i)
                j += ",";
            j += g_Runs[i];
        }
        j += "]}";
        return j;
    }
}
