#pragma once

inline unsigned long CmlStartT0()
{
    static unsigned long ulT0 = 0;
    if (!ulT0)
    {
        char szBuf[32] = {};
        if (GetEnvironmentVariableA("CML_T0", szBuf, sizeof(szBuf)) > 0)
            ulT0 = strtoul(szBuf, nullptr, 10);
        if (!ulT0)
        {
            ulT0 = GetTickCount32();
            SetEnvironmentVariableA("CML_T0", SString("%lu", ulT0));
        }
    }
    return ulT0;
}

inline void CmlStartMark(const SString& strStage)
{
    WriteDebugEvent(SString("Czas startu: %s %lu ms", *strStage, GetTickCount32() - CmlStartT0()));
}
