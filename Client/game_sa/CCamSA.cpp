/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        game_sa/CCamSA.cpp
 *  PURPOSE:     Camera entity
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CCamSA.h"
#include "CGameSA.h"

extern CGameSA* pGame;

CEntity* CCamSA::GetTargetEntity() const
{
    CEntitySAInterface* pInterface = m_pInterface->CamTargetEntity;
    if (pInterface)
    {
        CPools* pPools = pGame->GetPools();
        return pPools->GetEntity((DWORD*)pInterface);
    }
    return nullptr;
}

void CCamSA::SetTargetEntity(CEntity* pEntity)
{
    using FnRef = void(__thiscall*)(CEntitySAInterface*, CEntitySAInterface**);
    CEntitySAInterface*  pNew = pEntity ? pEntity->GetInterface() : nullptr;
    CEntitySAInterface*& pRef = m_pInterface->CamTargetEntity;
    if (pRef == pNew)
        return;
    if (pRef && *reinterpret_cast<DWORD*>(pRef) != 0x863C40 && pGame->GetPools()->GetEntity(reinterpret_cast<DWORD*>(pRef)))
        reinterpret_cast<FnRef>(0x571A00)(pRef, &pRef);
    pRef = pNew;
    if (pRef)
        reinterpret_cast<FnRef>(0x571B70)(pRef, &pRef);
}

void CCamSA::GetDirection(float& fHorizontal, float& fVertical)
{
    fHorizontal = m_pInterface->m_fHorizontalAngle;
    fVertical = m_pInterface->m_fVerticalAngle;
}

void CCamSA::SetDirection(float fHorizontal, float fVertical)
{
    // Calculation @ sub 0x50F970
    m_pInterface->m_fHorizontalAngle = fHorizontal;
    m_pInterface->m_fVerticalAngle = fVertical;
}
