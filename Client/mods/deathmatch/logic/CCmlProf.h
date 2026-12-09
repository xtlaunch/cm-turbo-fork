#pragma once

extern const volatile bool* g_pCmlProfActive;

enum ECmlProfSection
{
    CML_PROF_LUA_RENDER = 0,
    CML_PROF_LUA_EVENT = 1,
    CML_PROF_LUA_TIMER = 2,
    CML_PROF_LUA_GC = 3
};

inline bool CmlProfOn()
{
    return g_pCmlProfActive && *g_pCmlProfActive;
}
