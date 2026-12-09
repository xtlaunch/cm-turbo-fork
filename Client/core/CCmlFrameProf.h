#pragma once

#include <string>
#include <intrin.h>

namespace CCmlFrameProf
{
    enum ESection
    {
        LUA_RENDER = 0,
        LUA_EVENT,
        LUA_TIMER,
        LUA_GC,
        MTA_PULSE,
        DX_GUI,
        CEF,
        PRESENT,
        LIMITER,
        GTA_WORLD,
        GTA_PHYSICS,
        GTA_STREAM,
        GTA_AUDIO,
        GTA_VISIBLE,
        GTA_PREP,
        GTA_SCENE,
        GTA_EFFECTS,
        GTA_2D,
        SECTION_COUNT
    };

    extern volatile bool g_bActive;
    extern int           g_iD3DDepth;
    extern DWORD         g_dwMainThread;

    enum ED3DKind
    {
        D3D_CALL = 0,
        D3D_DRAW,
        D3D_SHADER,
        D3D_KIND_COUNT
    };

    void D3DAdd(int iKind, unsigned long long ullTicks);

    inline bool D3DOnMain() { return __readfsdword(0x24) == g_dwMainThread; }

    inline unsigned long long D3DKindBegin() { return g_bActive && D3DOnMain() ? __rdtsc() : 0; }

    inline void D3DKindEnd(int iKind, unsigned long long ullStart)
    {
        if (ullStart)
            D3DAdd(iKind, __rdtsc() - ullStart);
    }

    class CD3DScope
    {
    public:
        CD3DScope() : m_ullStart(0), m_bOn(false)
        {
            if (g_bActive && D3DOnMain())
            {
                m_bOn = true;
                if (g_iD3DDepth++ == 0)
                    m_ullStart = __rdtsc();
            }
        }
        ~CD3DScope()
        {
            if (m_bOn && --g_iD3DDepth == 0 && m_ullStart)
                D3DAdd(D3D_CALL, __rdtsc() - m_ullStart);
        }

    private:
        unsigned long long m_ullStart;
        bool               m_bOn;
    };

    class CD3DKindScope
    {
    public:
        explicit CD3DKindScope(int iKind) : m_ullStart(0), m_iKind(iKind)
        {
            if (g_bActive && D3DOnMain())
                m_ullStart = __rdtsc();
        }
        ~CD3DKindScope()
        {
            if (m_ullStart)
                D3DAdd(m_iKind, __rdtsc() - m_ullStart);
        }

    private:
        unsigned long long m_ullStart;
        int                m_iKind;
    };

    void        Begin(int iSection, int iTag);
    void        End();
    int         Tag(const char* szName);
    void        FrameEnd();
    void        Pulse();
    bool        Start(int iSeconds);
    bool        IsRunning();
    std::string ResultsJson();
}
