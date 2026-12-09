#include "StdInc.h"
#include "CCmlDiag.h"
#include "CCrashDumpWriter.h"
#include <atomic>
#include <psapi.h>
#include <process.h>
#include <DbgHelp.h>
#include <vector>

namespace
{
    constexpr unsigned int EVENTS = 64;
    constexpr unsigned int MODELS = 16;
    constexpr unsigned int STACK_BYTES = 64 * 1024;
    constexpr unsigned int FREEZE_MS = 10000;
    constexpr unsigned int FREEZE_REPORTS = 3;
    constexpr unsigned int PROBE_BYTES = 2048;

    struct SEvent
    {
        DWORD        dwTick;
        unsigned int uiCount;
        char         szText[80];
    };

    SEvent                    ms_Events[EVENTS];
    SEvent                    ms_Models[MODELS];
    unsigned int              ms_uiEvents = 0;
    unsigned int              ms_uiModels = 0;
    CRITICAL_SECTION          ms_Lock;
    std::atomic<bool>         ms_bLockReady{false};
    struct SCapture
    {
        CONTEXT       context;
        bool          bContext;
        bool          bProbeDone;
        DWORD         dwThread;
        unsigned int  uiStack;
        unsigned char stack[STACK_BYTES];
        char          szProbe[PROBE_BYTES];
        DWORD         table[40000];
        DWORD         words[10 + 1024];
        int           seen[16];
    };

    SCapture                  ms_Crash;
    SCapture                  ms_Freeze;
    CRITICAL_SECTION          ms_ProbeLock;
    CCmlDiag::ScriptProbe     ms_pProbe = nullptr;
    std::atomic<bool>         ms_bCrash{false};
    std::atomic<DWORD>        ms_dwFreezeThread{0};
    DWORD                     ms_dwMainThread = 0;
    std::atomic<DWORD>        ms_dwBeat{0};
    std::atomic<int>          ms_iDiskDepth{0};
    std::atomic<DWORD>        ms_dwDiskSince{0};
    std::atomic<DWORD>        ms_dwDiskMs{0};
    HANDLE                    ms_hStop = nullptr;
    HANDLE                    ms_hThread = nullptr;
    HANDLE                    ms_hMain = nullptr;

    void Clean(char* szOut, size_t uiSize, const char* szIn)
    {
        size_t o = 0;
        for (; szIn && *szIn && o + 1 < uiSize; ++szIn)
        {
            const unsigned char c = static_cast<unsigned char>(*szIn);
            if (isalnum(c) || c == '_' || c == '-' || c == '.' || c == '[' || c == ']' || c == '/' || c == '\\' || c == ':' || c == ' ' || c == '(' || c == ')')
                szOut[o++] = static_cast<char>(c);
        }
        szOut[o] = 0;
    }

    void Push(SEvent* pRing, unsigned int uiSize, unsigned int& uiNext, const char* szText)
    {
        if (!ms_bLockReady)
            return;
        EnterCriticalSection(&ms_Lock);
        SEvent& last = pRing[(uiNext + uiSize - 1) % uiSize];
        if (uiNext > 0 && strcmp(last.szText, szText) == 0)
        {
            last.uiCount++;
            last.dwTick = GetTickCount32();
        }
        else
        {
            SEvent& event = pRing[uiNext % uiSize];
            event.dwTick = GetTickCount32();
            event.uiCount = 1;
            strncpy_s(event.szText, szText, _TRUNCATE);
            uiNext++;
        }
        LeaveCriticalSection(&ms_Lock);
    }

    void List(std::string& strOut, char cTag, const SEvent* pRing, unsigned int uiSize, unsigned int uiNext)
    {
        const DWORD  dwNow = GetTickCount32();
        unsigned int uiFirst = uiNext > uiSize ? uiNext - uiSize : 0;
        for (unsigned int i = uiFirst; i < uiNext; ++i)
        {
            const SEvent& event = pRing[i % uiSize];
            char          szText[81];
            Clean(szText, sizeof(szText), event.szText);
            char szLine[140];
            sprintf_s(szLine, "%c=%u %u %s\n", cTag, (dwNow - event.dwTick) / 1000, event.uiCount, szText);
            strOut += szLine;
        }
    }

    uintptr_t RegionEnd(uintptr_t uiAt)
    {
        MEMORY_BASIC_INFORMATION info;
        if (VirtualQuery(reinterpret_cast<const void*>(uiAt), &info, sizeof(info)) == 0 || info.State != MEM_COMMIT ||
            (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 || info.Protect == PAGE_EXECUTE)
            return 0;
        return reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
    }

    bool Readable(uintptr_t uiAt, size_t uiBytes)
    {
        const uintptr_t uiEnd = uiAt + uiBytes;
        if (uiEnd < uiAt)
            return false;
        while (uiAt < uiEnd)
        {
            const uintptr_t uiNext = RegionEnd(uiAt);
            if (uiNext <= uiAt)
                return false;
            uiAt = uiNext;
        }
        return true;
    }

    bool SafeRead(const void* pFrom, void* pTo, size_t uiBytes)
    {
        if (!Readable(reinterpret_cast<uintptr_t>(pFrom), uiBytes))
            return false;
        __try
        {
            memcpy(pTo, pFrom, uiBytes);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool SafeProbe(CCmlDiag::ScriptProbe pProbe, char* szOut, unsigned int uiSize, bool bLive)
    {
        __try
        {
            return pProbe(szOut, uiSize, bLive);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            szOut[0] = 0;
            return false;
        }
    }

    void CopyStack(SCapture& capture)
    {
        capture.uiStack = 0;
        const uintptr_t uiFrom = capture.context.Esp;
        const uintptr_t uiEnd = RegionEnd(uiFrom);
        if (uiEnd <= uiFrom)
            return;
        const auto uiBytes = static_cast<unsigned int>(std::min<uintptr_t>(uiEnd - uiFrom, STACK_BYTES)) & ~3u;
        if (SafeRead(reinterpret_cast<const void*>(uiFrom), capture.stack, uiBytes))
            capture.uiStack = uiBytes;
    }

    const char* EntityKind(unsigned char ucType)
    {
        switch (ucType & 7)
        {
            case 1:
                return "budynek";
            case 2:
                return "pojazd";
            case 3:
                return "postac";
            case 4:
                return "obiekt";
            case 5:
                return "atrapa";
        }
        return nullptr;
    }

    void FindModels(SCapture& capture, std::string& strOut)
    {
        DWORD dwTable = 0;
        int   iCount = 0;
        if (!SafeRead(reinterpret_cast<const void*>(0x403DA7), &dwTable, 4) || !SafeRead(reinterpret_cast<const void*>(0x407106), &iCount, 4))
            return;
        if (iCount < 1000 || iCount > 40000)
            return;
        if (!SafeRead(reinterpret_cast<const void*>(static_cast<uintptr_t>(dwTable)), capture.table, iCount * 4))
            return;

        unsigned int uiWords = 0;
        const DWORD  regs[] = {capture.context.Ecx, capture.context.Esi, capture.context.Edi, capture.context.Eax, capture.context.Ebx, capture.context.Edx};
        for (DWORD dwReg : regs)
            capture.words[uiWords++] = dwReg;
        const unsigned int uiRegs = uiWords;
        for (unsigned int i = 0; i + 4 <= capture.uiStack && i < 1024 * 4; i += 4)
            capture.words[uiWords++] = *reinterpret_cast<DWORD*>(capture.stack + i);

        int          iFound = 0;
        unsigned int uiSeen = 0;
        for (unsigned int i = 0; i < uiWords && iFound < 8; ++i)
        {
            const DWORD v = capture.words[i];
            if (v < 0x10000 || (v & 3) != 0 || v >= 0xFFFF0000)
                continue;
            int         iModel = -1;
            const char* szKind = nullptr;
            struct
            {
                DWORD          dwVtable;
                unsigned char  rest[0x1C];
                unsigned short usFlags;
                unsigned short usModel;
                unsigned char  more[0x12];
                unsigned char  ucType;
            } entity;
            DWORD dwCode = 0;
            if (SafeRead(reinterpret_cast<const void*>(static_cast<uintptr_t>(v)), &entity, sizeof(entity)) && entity.dwVtable >= 0x858000 &&
                entity.dwVtable < 0x8D0000)
            {
                if (entity.usModel < iCount && capture.table[entity.usModel] != 0 && EntityKind(entity.ucType) &&
                    SafeRead(reinterpret_cast<const void*>(static_cast<uintptr_t>(entity.dwVtable)), &dwCode, 4) && dwCode >= 0x401000 && dwCode < 0x857000)
                {
                    iModel = entity.usModel;
                    szKind = EntityKind(entity.ucType);
                }
                if (iModel < 0)
                {
                    for (int m = 0; m < iCount; ++m)
                    {
                        if (capture.table[m] == v)
                        {
                            iModel = m;
                            szKind = "opis modelu";
                            break;
                        }
                    }
                }
            }
            if (iModel < 0)
                continue;
            bool bSeen = false;
            for (unsigned int s = 0; s < uiSeen; ++s)
                bSeen = bSeen || capture.seen[s] == iModel;
            if (bSeen)
                continue;
            if (uiSeen < 16)
                capture.seen[uiSeen++] = iModel;
            char szLine[80];
            sprintf_s(szLine, "model=%d %s %s\n", iModel, i < uiRegs ? "rejestr" : "stos", szKind);
            strOut += szLine;
            iFound++;
        }
    }

    void Streaming(std::string& strOut)
    {
        struct SChannel
        {
            int modelIds[16];
            int offsets[16];
            int iStatus;
            int rest[5];
        } channels[2];
        static_assert(sizeof(SChannel) == 0x98, "SChannel");
        if (!SafeRead(reinterpret_cast<const void*>(0x8E4A60), channels, sizeof(channels)))
            return;
        for (const SChannel& channel : channels)
        {
            if (channel.iStatus == 0)
                continue;
            for (int iModel : channel.modelIds)
            {
                if (iModel < 0 || iModel > 60000)
                    continue;
                char szLine[32];
                sprintf_s(szLine, "wczytuje=%d\n", iModel);
                strOut += szLine;
            }
        }
    }

    unsigned int AllModules(std::vector<MODULEINFO>& infos, std::vector<HMODULE>& modules)
    {
        modules.resize(512);
        DWORD dwNeeded = 0;
        if (!K32EnumProcessModules(GetCurrentProcess(), modules.data(), static_cast<DWORD>(modules.size() * sizeof(HMODULE)), &dwNeeded))
            return 0;
        modules.resize(std::min<size_t>(modules.size(), dwNeeded / sizeof(HMODULE)));
        infos.resize(modules.size());
        for (size_t i = 0; i < modules.size(); ++i)
        {
            if (!K32GetModuleInformation(GetCurrentProcess(), modules[i], &infos[i], sizeof(MODULEINFO)))
                infos[i] = MODULEINFO{};
        }
        return static_cast<unsigned int>(modules.size());
    }

    unsigned int TimeStamp(const MODULEINFO& info)
    {
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS nt{};
        const auto       pBase = static_cast<const unsigned char*>(info.lpBaseOfDll);
        if (!SafeRead(pBase, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 || dos.e_lfanew > 0x10000)
            return 0;
        if (!SafeRead(pBase + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE)
            return 0;
        return nt.FileHeader.TimeDateStamp;
    }

    void Put(std::vector<unsigned char>& out, const void* pData, size_t uiBytes)
    {
        const auto p = static_cast<const unsigned char*>(pData);
        out.insert(out.end(), p, p + uiBytes);
    }

    template <class T>
    T* At(std::vector<unsigned char>& out, size_t uiOffset)
    {
        return reinterpret_cast<T*>(out.data() + uiOffset);
    }

    SString WriteFreeze(std::vector<unsigned char>& out)
    {
        const CONTEXT& context = ms_Freeze.context;
        const DWORD    dwThread = ms_Freeze.dwThread;
        std::vector<MODULEINFO> infos;
        std::vector<HMODULE>    modules;
        AllModules(infos, modules);

        const DWORD dwStackStart = context.Esp;
        for (unsigned int i = 0; i + 4 <= ms_Freeze.uiStack; i += 4)
        {
            DWORD& v = *reinterpret_cast<DWORD*>(ms_Freeze.stack + i);
            bool   bKeep = v >= dwStackStart && v < dwStackStart + ms_Freeze.uiStack;
            for (const MODULEINFO& info : infos)
            {
                const auto base = reinterpret_cast<uintptr_t>(info.lpBaseOfDll);
                if (v >= base && v < base + info.SizeOfImage)
                    bKeep = true;
            }
            if (!bKeep)
                v = 0;
        }

        out.clear();
        MINIDUMP_HEADER header{};
        header.Signature = MINIDUMP_SIGNATURE;
        header.Version = MINIDUMP_VERSION;
        header.NumberOfStreams = 5;
        header.StreamDirectoryRva = sizeof(header);
        header.TimeDateStamp = static_cast<ULONG32>(_time64(nullptr));
        Put(out, &header, sizeof(header));
        out.resize(sizeof(header) + 5 * sizeof(MINIDUMP_DIRECTORY));

        const auto stream = [&](int iIndex, ULONG32 ulType, size_t uiStart)
        {
            MINIDUMP_DIRECTORY dir{};
            dir.StreamType = ulType;
            dir.Location.DataSize = static_cast<ULONG32>(out.size() - uiStart);
            dir.Location.Rva = static_cast<RVA>(uiStart);
            memcpy(out.data() + sizeof(MINIDUMP_HEADER) + iIndex * sizeof(MINIDUMP_DIRECTORY), &dir, sizeof(dir));
        };

        SYSTEM_INFO system{};
        GetNativeSystemInfo(&system);
        MINIDUMP_SYSTEM_INFO info{};
        info.ProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
        info.NumberOfProcessors = static_cast<UCHAR>(std::min<DWORD>(system.dwNumberOfProcessors, 255));
        using RtlVersion = LONG(WINAPI*)(OSVERSIONINFOW*);
        OSVERSIONINFOW os{};
        os.dwOSVersionInfoSize = sizeof(os);
        if (const auto pVersion = reinterpret_cast<RtlVersion>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")); pVersion && pVersion(&os) == 0)
        {
            info.MajorVersion = os.dwMajorVersion;
            info.MinorVersion = os.dwMinorVersion;
            info.BuildNumber = os.dwBuildNumber;
        }
        size_t uiStart = out.size();
        Put(out, &info, sizeof(info));
        stream(0, SystemInfoStream, uiStart);

        const size_t uiContext = out.size();
        Put(out, &context, sizeof(context));
        const size_t uiStack = out.size();
        Put(out, ms_Freeze.stack, ms_Freeze.uiStack);

        MINIDUMP_THREAD thread{};
        thread.ThreadId = dwThread;
        thread.Stack.StartOfMemoryRange = dwStackStart;
        thread.Stack.Memory.DataSize = ms_Freeze.uiStack;
        thread.Stack.Memory.Rva = static_cast<RVA>(uiStack);
        thread.ThreadContext.DataSize = sizeof(context);
        thread.ThreadContext.Rva = static_cast<RVA>(uiContext);
        uiStart = out.size();
        const ULONG32 ulOne = 1;
        Put(out, &ulOne, 4);
        Put(out, &thread, sizeof(thread));
        stream(1, ThreadListStream, uiStart);

        MINIDUMP_EXCEPTION_STREAM exception{};
        exception.ThreadId = dwThread;
        exception.ExceptionRecord.ExceptionCode = CUSTOM_EXCEPTION_CODE_WATCHDOG_TIMEOUT;
        exception.ExceptionRecord.ExceptionAddress = context.Eip;
        exception.ThreadContext = thread.ThreadContext;
        uiStart = out.size();
        Put(out, &exception, sizeof(exception));
        stream(2, ExceptionStream, uiStart);

        std::vector<RVA> names;
        for (HMODULE hModule : modules)
        {
            wchar_t szPath[512]{};
            K32GetModuleFileNameExW(GetCurrentProcess(), hModule, szPath, 511);
            names.push_back(static_cast<RVA>(out.size()));
            const ULONG32 ulBytes = static_cast<ULONG32>(wcslen(szPath) * 2);
            Put(out, &ulBytes, 4);
            Put(out, szPath, ulBytes + 2);
        }
        uiStart = out.size();
        const ULONG32 ulCount = static_cast<ULONG32>(modules.size());
        Put(out, &ulCount, 4);
        for (size_t i = 0; i < modules.size(); ++i)
        {
            MINIDUMP_MODULE module{};
            module.BaseOfImage = reinterpret_cast<uintptr_t>(infos[i].lpBaseOfDll);
            module.SizeOfImage = infos[i].SizeOfImage;
            module.TimeDateStamp = TimeStamp(infos[i]);
            module.ModuleNameRva = names[i];
            Put(out, &module, sizeof(module));
        }
        stream(3, ModuleListStream, uiStart);

        uiStart = out.size();
        Put(out, &ulOne, 4);
        Put(out, &thread.Stack, sizeof(thread.Stack));
        stream(4, MemoryListStream, uiStart);

        CreateDirectoryA(CalcMTASAPath("mta\\dumps"), nullptr);
        CreateDirectoryA(CalcMTASAPath("mta\\dumps\\private"), nullptr);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        const SString strPath = CalcMTASAPath(
            SString("mta\\dumps\\private\\cmfreeze_%04d%02d%02d_%02d%02d%02d.dmp", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond));
        if (ms_bCrash || !FileSave(strPath, out.data(), out.size()))
            return "";

        CBuffer buffer;
        CCrashDumpWriter::GetCmlInfo(buffer);
        CCrashDumpWriter::AppendToDumpFile(strPath, buffer, 'CMLs', 'CMLe');
        return strPath;
    }

    bool CaptureMain()
    {
        CONTEXT& context = ms_Freeze.context;
        context = CONTEXT{};
        ms_Freeze.szProbe[0] = 0;
        ms_Freeze.uiStack = 0;
        EnterCriticalSection(&ms_ProbeLock);
        if (ms_bCrash || SuspendThread(ms_hMain) == static_cast<DWORD>(-1))
        {
            LeaveCriticalSection(&ms_ProbeLock);
            return false;
        }
        context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER | CONTEXT_SEGMENTS;
        const bool bOk = GetThreadContext(ms_hMain, &context) != FALSE;
        if (bOk)
        {
            CopyStack(ms_Freeze);
            if (ms_pProbe)
                SafeProbe(ms_pProbe, ms_Freeze.szProbe, sizeof(ms_Freeze.szProbe), true);
        }
        ResumeThread(ms_hMain);
        LeaveCriticalSection(&ms_ProbeLock);
        return bOk;
    }

    bool UserMoving()
    {
        GUITHREADINFO info{};
        info.cbSize = sizeof(info);
        return GetGUIThreadInfo(ms_dwMainThread, &info) && (info.flags & (GUI_INMOVESIZE | GUI_INMENUMODE | GUI_SYSTEMMENUMODE | GUI_POPUPMENUMODE)) != 0;
    }

    void Ended(const SString& strPath, DWORD dwStart)
    {
        const SString strText("ms=%u\n", GetTickCount32() - dwStart);
        CBuffer       buffer;
        {
            CBufferWriteStream stream(buffer);
            stream.WriteBytes(strText.c_str(), static_cast<int>(strText.length()));
        }
        CCrashDumpWriter::AppendToDumpFile(strPath, buffer, 'FRZs', 'FRZe');
    }

    void FreezeLoop()
    {
        std::vector<unsigned char> out;
        out.reserve(512 * 1024);
        DWORD        dwLoop = GetTickCount32();
        DWORD        dwBlind = 0;
        DWORD        dwBeat = 0;
        unsigned int uiReports = 0;
        SString      strOpen;
        while (WaitForSingleObject(ms_hStop, 500) == WAIT_TIMEOUT && !ms_bCrash)
        {
            const DWORD dwNow = GetTickCount32();
            const DWORD dwLast = ms_dwBeat;
            if (dwNow - dwLoop > 3000 || UserMoving() || IsIconic(CCore::GetSingleton().GetHookedWindow()))
                dwBlind = dwNow;
            dwLoop = dwNow;
            if (dwLast != dwBeat)
            {
                if (!strOpen.empty())
                {
                    Ended(strOpen, dwBeat);
                    strOpen.clear();
                }
                dwBeat = dwLast;
                continue;
            }
            if (!strOpen.empty() || uiReports >= FREEZE_REPORTS || dwNow - dwLast < FREEZE_MS || (dwBlind && dwNow - dwBlind < FREEZE_MS) || IsDebuggerPresent())
                continue;
            DWORD dwDisk = ms_dwDiskMs;
            if (ms_iDiskDepth > 0)
                dwDisk += dwNow - ms_dwDiskSince;
            if (dwNow - dwLast < 60000 && static_cast<unsigned long long>(dwDisk) * 10 >= static_cast<unsigned long long>(dwNow - dwLast) * 7)
                continue;
            uiReports++;
            if (!CaptureMain() || ms_dwBeat != dwLast)
                continue;
            ms_Freeze.bContext = true;
            ms_Freeze.bProbeDone = true;
            ms_Freeze.dwThread = ms_dwMainThread;
            strOpen = WriteFreeze(out);
        }
    }

    unsigned int __stdcall FreezeThread(void*)
    {
        ms_dwFreezeThread = GetCurrentThreadId();
        try
        {
            FreezeLoop();
        }
        catch (...)
        {
        }
        return 0;
    }
}

void CCmlDiag::Trail(const char* szText, const char* szName, int iNumber)
{
    char szName2[49];
    Clean(szName2, sizeof(szName2), szName);
    char szLine[80];
    if (iNumber >= 0)
        _snprintf_s(szLine, _TRUNCATE, "%s%s%s %d", szText, szName2[0] ? " " : "", szName2, iNumber);
    else
        _snprintf_s(szLine, _TRUNCATE, "%s%s%s", szText, szName2[0] ? " " : "", szName2);
    Push(ms_Events, EVENTS, ms_uiEvents, szLine);
}

void CCmlDiag::Model(const char* szKind, int iModel)
{
    char szLine[80];
    _snprintf_s(szLine, _TRUNCATE, "%s %d", szKind, iModel);
    Push(ms_Models, MODELS, ms_uiModels, szLine);
}

void CCmlDiag::SetScriptProbe(ScriptProbe pProbe)
{
    if (!ms_bLockReady)
        return;
    EnterCriticalSection(&ms_ProbeLock);
    ms_pProbe = pProbe;
    LeaveCriticalSection(&ms_ProbeLock);
}

void CCmlDiag::SetContext(const CONTEXT* pContext)
{
    CONTEXT context;
    if (!pContext || !SafeRead(pContext, &context, sizeof(context)))
        return;
    ms_bCrash = true;
    if (ms_hStop)
        SetEvent(ms_hStop);
    ms_Crash.context = context;
    ms_Crash.bContext = true;
    ms_Crash.bProbeDone = false;
    ms_Crash.dwThread = GetCurrentThreadId();
    CopyStack(ms_Crash);
}

void CCmlDiag::Append(std::string& strOut)
{
    const DWORD dwSelf = GetCurrentThreadId();
    SCapture&   capture = dwSelf == ms_dwFreezeThread ? ms_Freeze : ms_Crash;
    strOut += (capture.dwThread == 0 || ms_dwMainThread == 0) ? "watek=nieznany\n" : capture.dwThread == ms_dwMainThread ? "watek=glowny\n" : "watek=inny\n";
    if (capture.bContext)
        FindModels(capture, strOut);
    Streaming(strOut);
    if (!capture.bProbeDone && ms_bLockReady)
    {
        capture.szProbe[0] = 0;
        for (int i = 0; i < 20; ++i)
        {
            if (TryEnterCriticalSection(&ms_ProbeLock))
            {
                if (ms_pProbe)
                    SafeProbe(ms_pProbe, capture.szProbe, sizeof(capture.szProbe), dwSelf != ms_dwMainThread);
                LeaveCriticalSection(&ms_ProbeLock);
                break;
            }
            Sleep(10);
        }
    }
    strOut += capture.szProbe;
    const bool bLocked = ms_bLockReady && TryEnterCriticalSection(&ms_Lock);
    List(strOut, 'm', ms_Models, MODELS, ms_uiModels);
    List(strOut, 'e', ms_Events, EVENTS, ms_uiEvents);
    if (bLocked)
        LeaveCriticalSection(&ms_Lock);
}

void CCmlDiag::Beat()
{
    ms_dwBeat = GetTickCount32();
    ms_dwDiskMs = 0;
}

void CCmlDiag::DiskWait(bool bBegin)
{
    if (!ms_dwMainThread || GetCurrentThreadId() != ms_dwMainThread)
        return;
    if (bBegin)
    {
        if (ms_iDiskDepth++ == 0)
            ms_dwDiskSince = GetTickCount32();
    }
    else if (ms_iDiskDepth > 0 && --ms_iDiskDepth == 0)
        ms_dwDiskMs += GetTickCount32() - ms_dwDiskSince;
}

void CCmlDiag::StartFreezeWatch()
{
    if (ms_hThread)
        return;
    ms_dwMainThread = GetCurrentThreadId();
    Beat();
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &ms_hMain, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
                         FALSE, 0))
        return;
    ms_hStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (ms_hStop)
        ms_hThread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 128 * 1024, FreezeThread, nullptr, 0, nullptr));
}

void CCmlDiag::StopFreezeWatch()
{
    if (ms_hStop)
        SetEvent(ms_hStop);
    if (ms_hThread && GetCurrentThreadId() != ms_dwFreezeThread)
        WaitForSingleObject(ms_hThread, 2000);
}

namespace
{
    constexpr unsigned int SAVED = 24;
    constexpr DWORD        SAVED_FIRST_MS = 15000;
    constexpr DWORD        SAVED_EVERY_MS = 60000;

    struct SSaved
    {
        char         szKind[16];
        int          iModel;
        char         szResource[64];
        char         szFile[96];
        unsigned int uiCount;
        unsigned int uiPending;
        bool         bOwnerTried;
    };

    SSaved               ms_Saved[SAVED];
    unsigned int         ms_uiSaved = 0;
    CRITICAL_SECTION     ms_SavedLock;
    std::atomic<bool>    ms_bSavedDirty{false};
    DWORD                ms_dwSavedFirst = 0;
    DWORD                ms_dwSavedWrite = 0;
    unsigned int         ms_uiSavedFiles = 0;
    CCmlDiag::ModelOwner ms_pOwner = nullptr;

    void CleanName(char* szOut, size_t uiSize, const char* szIn)
    {
        size_t o = 0;
        for (; szIn && *szIn && o + 1 < uiSize; ++szIn)
        {
            const unsigned char c = static_cast<unsigned char>(*szIn);
            if (c < 128 && (isalnum(c) || c == '_' || c == '-' || c == '.' || c == '/'))
                szOut[o++] = static_cast<char>(c);
            else if (c == '\\')
                szOut[o++] = '/';
        }
        szOut[o] = 0;
    }
}

void CCmlDiag::Saved(const char* szKind, int iModel, const char* szResource, const char* szFile)
{
    if (!ms_bLockReady || ms_bCrash)
        return;
    char szK[16], szR[64], szF[96];
    CleanName(szK, sizeof(szK), szKind);
    CleanName(szR, sizeof(szR), szResource);
    CleanName(szF, sizeof(szF), szFile);
    if (!szK[0])
        return;
    EnterCriticalSection(&ms_SavedLock);
    SSaved* pFound = nullptr;
    for (unsigned int i = 0; i < ms_uiSaved && !pFound; ++i)
    {
        SSaved& s = ms_Saved[i];
        if (s.iModel == iModel && !strcmp(s.szKind, szK) && !strcmp(s.szFile, szF) && (!szR[0] || !strcmp(s.szResource, szR)))
            pFound = &s;
    }
    if (!pFound && ms_uiSaved < SAVED)
    {
        pFound = &ms_Saved[ms_uiSaved++];
        *pFound = SSaved{};
        strcpy_s(pFound->szKind, szK);
        strcpy_s(pFound->szResource, szR);
        strcpy_s(pFound->szFile, szF);
        pFound->iModel = iModel;
    }
    if (pFound && pFound->uiCount < 1000000)
    {
        pFound->uiCount++;
        pFound->uiPending++;
        if (!ms_bSavedDirty)
            ms_dwSavedFirst = GetTickCount32();
        ms_bSavedDirty = true;
    }
    LeaveCriticalSection(&ms_SavedLock);
}

void CCmlDiag::SetModelOwner(ModelOwner pOwner)
{
    if (!ms_bLockReady)
        return;
    EnterCriticalSection(&ms_SavedLock);
    ms_pOwner = pOwner;
    LeaveCriticalSection(&ms_SavedLock);
}

void CCmlDiag::SavedPulse(bool bFlush)
{
    if (!ms_bLockReady || !ms_bSavedDirty || ms_bCrash)
        return;
    const DWORD dwNow = GetTickCount32();
    EnterCriticalSection(&ms_SavedLock);
    for (unsigned int i = 0; i < ms_uiSaved; ++i)
    {
        SSaved& s = ms_Saved[i];
        if (s.bOwnerTried || s.szResource[0] || s.iModel < 0 || !ms_pOwner)
            continue;
        s.bOwnerTried = true;
        char szOwner[64] = {};
        if (ms_pOwner(s.iModel, szOwner, sizeof(szOwner)))
            CleanName(s.szResource, sizeof(s.szResource), szOwner);
    }
    const bool bTime = ms_dwSavedWrite ? dwNow - ms_dwSavedWrite >= SAVED_EVERY_MS && dwNow - ms_dwSavedFirst >= SAVED_FIRST_MS
                                       : dwNow - ms_dwSavedFirst >= SAVED_FIRST_MS;
    if (!bFlush && !bTime)
    {
        LeaveCriticalSection(&ms_SavedLock);
        return;
    }
    SString strText = "cmsaved 1\n";
    for (unsigned int i = 0; i < ms_uiSaved; ++i)
    {
        SSaved& s = ms_Saved[i];
        if (!s.uiPending)
            continue;
        strText += SString("%s|%d|%s|%s|%u\n", s.szKind, s.iModel, s.szResource, s.szFile, s.uiPending);
        s.uiPending = 0;
    }
    ms_bSavedDirty = false;
    ms_dwSavedWrite = dwNow;
    const unsigned int uiFile = ++ms_uiSavedFiles;
    LeaveCriticalSection(&ms_SavedLock);

    CreateDirectoryA(CalcMTASAPath("mta\\dumps"), nullptr);
    CreateDirectoryA(CalcMTASAPath("mta\\dumps\\private"), nullptr);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const SString strPath = CalcMTASAPath(SString("mta\\dumps\\private\\cmsaved_%04d%02d%02d_%02d%02d%02d_%u.txt", now.wYear, now.wMonth, now.wDay, now.wHour,
                                                  now.wMinute, now.wSecond, uiFile));
    FileSave(strPath, strText.data(), strText.size());
}

static const bool ms_bInit = []
{
    InitializeCriticalSection(&ms_Lock);
    InitializeCriticalSection(&ms_ProbeLock);
    InitializeCriticalSection(&ms_SavedLock);
    ms_bLockReady = true;
    return true;
}();
