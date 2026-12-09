/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        sdk/CChecksum.h
 *  PURPOSE:     Checksum class
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/
// Note: Cannot use #pragma once here, due to a duplicate existing in publicsdk
#ifndef __CChecksum_H
#define __CChecksum_H

#include <variant>
#include <thread>
#include <chrono>
#include "SharedUtil.Hash.h"
#include "SharedUtil.File.h"
#include "SString.h"
#include <bochs_internal/bochs_crc32.h>

#if defined(_WIN32) && defined(MTA_CLIENT)
    #include <unordered_map>
    #include <mutex>
    #include <random>
#endif

// Depends on CMD5Hasher and CRCGenerator
class CChecksum
{
public:
    CChecksum() : ulCRC(0), md5{} {}

    // Comparison operators
    bool operator==(const CChecksum& other) const { return ulCRC == other.ulCRC && memcmp(md5.data, other.md5.data, sizeof(md5.data)) == 0; }

    bool operator!=(const CChecksum& other) const { return !operator==(other); }

#if defined(_WIN32) && defined(MTA_CLIENT)
private:
    struct CacheEntry
    {
        std::uint64_t size, mtime;
        unsigned long crc;
        MD5           md5;
    };
    static std::unordered_map<std::string, CacheEntry>& Cache()
    {
        static std::unordered_map<std::string, CacheEntry> c;
        return c;
    }
    static std::mutex& CacheMtx()
    {
        static std::mutex m;
        return m;
    }

public:
    using DiskWaitFn = void (*)(bool);
    static DiskWaitFn& DiskWaitHook()
    {
        static DiskWaitFn fn = nullptr;
        return fn;
    }

private:
    struct SDiskWaitScope
    {
        SDiskWaitScope()
        {
            if (DiskWaitHook())
                DiskWaitHook()(true);
        }
        ~SDiskWaitScope()
        {
            if (DiskWaitHook())
                DiskWaitHook()(false);
        }
    };
    struct SJoinEntry
    {
        std::uint64_t size, mtime;
        unsigned long crc;
        MD5           md5;
        std::uint32_t day;
    };
    struct SJoinCache
    {
        std::unordered_map<std::string, SJoinEntry> map;
        bool                                        bLoaded = false;
        bool                                        bDirty = false;
    };
    static SJoinCache& JoinCache()
    {
        static SJoinCache c;
        return c;
    }
    static std::uint32_t TodayIndex()
    {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        return static_cast<std::uint32_t>(FileTimeValue(ft.dwHighDateTime, ft.dwLowDateTime) / 864000000000ULL);
    }
    static SString JoinCachePath() { return SharedUtil::CalcMTASAPath("mta\\cml_sums.dat"); }
    static std::string NormKey(const SString& strFilename)
    {
        std::string key = strFilename;
        for (char& c : key)
        {
            if (c >= 'A' && c <= 'Z')
                c += 32;
            if (c == '\\')
                c = '/';
        }
        return key;
    }
    static void JoinCacheLoadLocked()
    {
        SJoinCache& jc = JoinCache();
        if (jc.bLoaded)
            return;
        jc.bLoaded = true;
        SString strData;
        if (!SharedUtil::FileLoad(JoinCachePath(), strData, 64 * 1024 * 1024) || strData.length() < 4 || strData.compare(0, 4, "CMS1") != 0)
            return;
        const std::uint32_t uiToday = TodayIndex();
        const char*         p = strData.data() + 4;
        const char*         pEnd = strData.data() + strData.length();
        constexpr size_t    FIXED = 8 + 8 + 4 + 16 + 4 + 2;
        while (static_cast<size_t>(pEnd - p) >= FIXED && jc.map.size() < 200000)
        {
            SJoinEntry e{};
            std::uint32_t uiCrc = 0;
            std::uint16_t usLen = 0;
            memcpy(&e.size, p, 8);
            memcpy(&e.mtime, p + 8, 8);
            memcpy(&uiCrc, p + 16, 4);
            memcpy(e.md5.data, p + 20, 16);
            memcpy(&e.day, p + 36, 4);
            memcpy(&usLen, p + 40, 2);
            p += FIXED;
            if (usLen == 0 || static_cast<size_t>(pEnd - p) < usLen)
                break;
            e.crc = uiCrc;
            if (e.day <= uiToday && uiToday - e.day <= 45)
                jc.map[std::string(p, usLen)] = e;
            p += usLen;
        }
    }

public:
    static void ClearChecksumCache()
    {
        std::lock_guard<std::mutex> l(CacheMtx());
        Cache().clear();
    }

    static std::variant<CChecksum, std::string> GenerateChecksumFromFile(const SString& strFilename)
    {
        const std::string key = NormKey(strFilename);

        if (!SharedUtil::IsFilePathSafe(strFilename.c_str()))
            return SString("Could not read: %s", strFilename.c_str());

        WString wide;
        try
        {
            wide = SharedUtil::FromUTF8(strFilename);
        }
        catch (...)
        {
        }

        SDiskWaitScope diskWait;
        HANDLE         hFile = wide.empty() ? INVALID_HANDLE_VALUE
                                    : CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return SString("File not found or inaccessible: %s", strFilename.c_str());

        std::unique_ptr<void, BOOL(WINAPI*)(HANDLE)> guard(hFile, &CloseHandle);

        BY_HANDLE_FILE_INFORMATION before{};
        if (!GetFileInformationByHandle(hFile, &before))
            return SString("Could not read: %s", strFilename.c_str());

        const std::uint64_t sz = FileTimeValue(before.nFileSizeHigh, before.nFileSizeLow);
        const std::uint64_t mt = FileTimeValue(before.ftLastWriteTime.dwHighDateTime, before.ftLastWriteTime.dwLowDateTime);
        {
            std::lock_guard<std::mutex> l(CacheMtx());
            auto                        it = Cache().find(key);
            if (it != Cache().end() && it->second.size == sz && it->second.mtime == mt)
            {
                CChecksum cached;
                cached.ulCRC = it->second.crc;
                cached.md5 = it->second.md5;
                return cached;
            }
        }

        CChecksum     r;
        CMD5Hasher    hasher;
        std::uint64_t total = 0;
        unsigned char chunk[65536];
        hasher.Init();
        for (;;)
        {
            DWORD n = 0;
            if (!ReadFile(hFile, chunk, sizeof(chunk), &n, nullptr))
                return SString("Could not read: %s", strFilename.c_str());
            if (n == 0)
                break;
            r.ulCRC = CRCGenerator::GetCRCFromBuffer(reinterpret_cast<const char*>(chunk), n, r.ulCRC);
            hasher.Update(chunk, n);
            total += n;
        }
        hasher.Finalize();
        memcpy(r.md5.data, hasher.GetResult(), sizeof(r.md5.data));

        BY_HANDLE_FILE_INFORMATION after{};
        if (total == sz && GetFileInformationByHandle(hFile, &after) && FileTimeValue(after.nFileSizeHigh, after.nFileSizeLow) == sz &&
            FileTimeValue(after.ftLastWriteTime.dwHighDateTime, after.ftLastWriteTime.dwLowDateTime) == mt)
        {
            std::lock_guard<std::mutex> l(CacheMtx());
            Cache()[key] = {sz, mt, r.ulCRC, r.md5};
        }
        return r;
    }

    static std::variant<CChecksum, std::string> GenerateJoinChecksumFromFile(const SString& strFilename)
    {
        const std::string key = NormKey(strFilename);
        WString           wide;
        try
        {
            wide = SharedUtil::FromUTF8(strFilename);
        }
        catch (...)
        {
        }
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (!wide.empty() && SharedUtil::IsFilePathSafe(strFilename.c_str()) && GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &attr) &&
            !(attr.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            const std::uint64_t sz = FileTimeValue(attr.nFileSizeHigh, attr.nFileSizeLow);
            const std::uint64_t mt = FileTimeValue(attr.ftLastWriteTime.dwHighDateTime, attr.ftLastWriteTime.dwLowDateTime);
            std::lock_guard<std::mutex> l(CacheMtx());
            JoinCacheLoadLocked();
            SJoinCache& jc = JoinCache();
            auto        it = jc.map.find(key);
            if (it != jc.map.end() && it->second.size == sz && it->second.mtime == mt)
            {
                static std::mt19937 rng{std::random_device{}()};
                if (rng() % 8 != 0)
                {
                    const std::uint32_t uiToday = TodayIndex();
                    if (it->second.day != uiToday)
                    {
                        it->second.day = uiToday;
                        jc.bDirty = true;
                    }
                    CChecksum cached;
                    cached.ulCRC = it->second.crc;
                    cached.md5 = it->second.md5;
                    return cached;
                }
            }
        }
        auto result = GenerateChecksumFromFile(strFilename);
        if (const CChecksum* pSum = std::get_if<CChecksum>(&result))
        {
            std::lock_guard<std::mutex> l(CacheMtx());
            JoinCacheLoadLocked();
            SJoinCache& jc = JoinCache();
            auto        old = jc.map.find(key);
            if (old != jc.map.end() && old->second.crc != pSum->ulCRC)
            {
                jc.map.clear();
                jc.bDirty = true;
            }
            auto it = Cache().find(key);
            if (it != Cache().end())
            {
                jc.map[key] = {it->second.size, it->second.mtime, pSum->ulCRC, pSum->md5, TodayIndex()};
                jc.bDirty = true;
            }
        }
        return result;
    }

    static CChecksum GenerateJoinChecksumFromFileUnsafe(const SString& strFilename)
    {
        auto result = GenerateJoinChecksumFromFile(strFilename);
        if (std::holds_alternative<std::string>(result))
            return CChecksum();
        return std::get<CChecksum>(result);
    }

    static void SaveJoinChecksumCache(bool bForce = false)
    {
        static ULONGLONG s_ullLastSave = 0;
        std::string      strOut;
        {
            std::lock_guard<std::mutex> l(CacheMtx());
            SJoinCache&                 jc = JoinCache();
            if (!jc.bDirty)
                return;
            const ULONGLONG ullNow = static_cast<ULONGLONG>(SharedUtil::GetTickCount64_());
            if (!bForce && s_ullLastSave && ullNow - s_ullLastSave < 20000)
                return;
            s_ullLastSave = ullNow;
            jc.bDirty = false;
            strOut.reserve(4 + jc.map.size() * 120);
            strOut.append("CMS1", 4);
            for (const auto& kv : jc.map)
            {
                if (kv.first.empty() || kv.first.length() > 65535)
                    continue;
                const std::uint32_t uiCrc = static_cast<std::uint32_t>(kv.second.crc);
                const std::uint16_t usLen = static_cast<std::uint16_t>(kv.first.length());
                strOut.append(reinterpret_cast<const char*>(&kv.second.size), 8);
                strOut.append(reinterpret_cast<const char*>(&kv.second.mtime), 8);
                strOut.append(reinterpret_cast<const char*>(&uiCrc), 4);
                strOut.append(reinterpret_cast<const char*>(kv.second.md5.data), 16);
                strOut.append(reinterpret_cast<const char*>(&kv.second.day), 4);
                strOut.append(reinterpret_cast<const char*>(&usLen), 2);
                strOut.append(kv.first);
            }
        }
        const SString strPath = JoinCachePath();
        const SString strTmp = strPath + ".tmp";
        if (SharedUtil::FileSave(strTmp, strOut.data(), static_cast<unsigned long>(strOut.length())))
        {
            if (!MoveFileExW(SharedUtil::FromUTF8(strTmp).c_str(), SharedUtil::FromUTF8(strPath).c_str(), MOVEFILE_REPLACE_EXISTING))
                SharedUtil::FileDelete(strTmp);
        }
    }

private:
    static std::uint64_t FileTimeValue(DWORD high, DWORD low) { return (std::uint64_t(high) << 32) | low; }

public:
#else
    static void ClearChecksumCache() {}

    // Server and non-Windows builds use the original implementation
    static std::variant<CChecksum, std::string> GenerateChecksumFromFile(const SString& strFilename)
    {
        constexpr int maxRetries = 3;
        constexpr int retryDelayMs = 50;
        int           lastErrno = 0;
        int           attemptsMade = 0;

        for (int attempt = 0; attempt < maxRetries; ++attempt)
        {
            ++attemptsMade;

            if (attempt > 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(retryDelayMs * attempt));

            errno = 0;

            CChecksum result;
            result.ulCRC = CRCGenerator::GetCRCFromFile(strFilename);

            if (errno)
            {
                lastErrno = errno;
                if (errno == ENOENT)
                    break;
                continue;
            }

            errno = 0;
            bool success = CMD5Hasher().Calculate(strFilename, result.md5);

            if (!success)
            {
                lastErrno = errno ? errno : EIO;
                if (errno == ENOENT)
                    break;
                continue;
            }

            return result;
        }

        if (lastErrno == ENOENT)
            return SString("File not found: %s", strFilename.c_str());

        return SString("Could not checksum '%s' after %d attempt%s: %s", strFilename.c_str(), attemptsMade, attemptsMade == 1 ? "" : "s",
                       lastErrno ? std::strerror(lastErrno) : "Unknown error");
    }
#endif

    // GenerateChecksumFromFileUnsafe should never ever be used unless you are a bad person. Or unless you really know what you're doing.
    // If it's the latter, please leave a code comment somewhere explaining why. Otherwise we'll think it's just code that hasn't been migrated yet.
    static CChecksum GenerateChecksumFromFileUnsafe(const SString& strFilename)
    {
        auto result = GenerateChecksumFromFile(strFilename);

        // If it holds an error message, just return a default CChecksum
        if (std::holds_alternative<std::string>(result))
            return CChecksum();

        return std::get<CChecksum>(result);
    }

    static CChecksum GenerateChecksumFromBuffer(const char* cpBuffer, unsigned long ulLength)
    {
        CChecksum result;
        result.ulCRC = CRCGenerator::GetCRCFromBuffer(cpBuffer, ulLength);
        CMD5Hasher().Calculate(cpBuffer, ulLength, result.md5);
        return result;
    }

    unsigned long ulCRC;
    MD5           md5;
};

#endif
