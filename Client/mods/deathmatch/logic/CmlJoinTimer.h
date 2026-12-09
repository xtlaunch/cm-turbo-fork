#pragma once

inline unsigned long CmlJoinT0()
{
    char szBuf[32] = {};
    if (GetEnvironmentVariableA("CML_J0", szBuf, sizeof(szBuf)) > 0)
        return strtoul(szBuf, nullptr, 10);
    return 0;
}

inline void CmlJoinMark(const SString& strStage)
{
    const unsigned long ulT0 = CmlJoinT0();
    if (ulT0)
        WriteDebugEvent(SString("Czas wejscia: %s %lu ms", *strStage, GetTickCount32() - ulT0));
}
