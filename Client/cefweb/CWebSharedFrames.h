#pragma once

#include <d3d9.h>
#include <d3d11_1.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class CWebSharedFrames
{
public:
    static constexpr unsigned int SLOTS = 3;

    static bool Probe(IDirect3DDevice9* pDevice, std::string& strInfo);
    static bool IsEnabled();
    static void Disable();

    ~CWebSharedFrames();

    bool OnFrame(HANDLE hTexture, const RECT& visible);
    bool OnPopupFrame(HANDLE hTexture, const RECT& visible);
    void SetPopup(bool bShown, int x, int y);
    bool Update(IDirect3DDevice9* pDevice, unsigned int uiGeneration, unsigned int uiWidth, unsigned int uiHeight);
    bool HasNewFrame() const { return m_iPresent >= 0; }
    bool Present(IDirect3DDevice9* pDevice, IDirect3DSurface9* pTarget);
    void Redraw();
    void ReleaseDevice9();
    void ReleaseSlots();
    bool HasImage() const;

    static bool ReadBack(HANDLE hTexture, const RECT& visible, std::vector<BYTE>& out, int& iWidth, int& iHeight);

private:
    enum class EState
    {
        Closed,
        Free,
        Writing,
        Ready,
        Reading
    };

    struct SSlot
    {
        ID3D11Texture2D*   pTex11 = nullptr;
        ID3D11Query*       pQuery11 = nullptr;
        HANDLE             hShared = nullptr;
        IDirect3DTexture9* pTex9 = nullptr;
        IDirect3DQuery9*   pQuery9 = nullptr;
        EState             eState = EState::Closed;
        uint64_t           ullSeq = 0;
    };

    bool CopyFrame(HANDLE hTexture, const RECT& visible, ID3D11Texture2D*& pDest);
    bool CreateSlots(unsigned int uiWidth, unsigned int uiHeight);
    void Push();
    void ReleaseAll();

    mutable std::mutex m_Mutex;
    SSlot              m_Slots[SLOTS];
    ID3D11Texture2D*   m_pLast = nullptr;
    ID3D11Texture2D*   m_pPopup = nullptr;
    unsigned int       m_uiWidth = 0;
    unsigned int       m_uiHeight = 0;
    unsigned int       m_uiSlotWidth = 0;
    unsigned int       m_uiSlotHeight = 0;
    unsigned int       m_uiGeneration = 0;
    uint64_t           m_ullSeq = 0;
    uint64_t           m_ullShown = 0;
    int                m_iPresent = -1;
    int                m_iPopupX = 0;
    int                m_iPopupY = 0;
    bool               m_bPopup = false;
    bool               m_bNeedPush = false;
};
