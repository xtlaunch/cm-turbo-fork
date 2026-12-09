#pragma once

#include <string>

class CCmlDiag
{
public:
    using ScriptProbe = bool (*)(char* szOut, unsigned int uiSize, bool bLive);

    static void Trail(const char* szText, const char* szName = nullptr, int iNumber = -1);
    static void Model(const char* szKind, int iModel);
    static void SetScriptProbe(ScriptProbe pProbe);
    static void SetContext(const CONTEXT* pContext);
    static void Append(std::string& strOut);
    static void Beat();
    static void DiskWait(bool bBegin);
    static void StartFreezeWatch();
    static void StopFreezeWatch();

    using ModelOwner = bool (*)(int iModel, char* szOut, unsigned int uiSize);
    static void Saved(const char* szKind, int iModel, const char* szResource, const char* szFile);
    static void SetModelOwner(ModelOwner pOwner);
    static void SavedPulse(bool bFlush);
};
