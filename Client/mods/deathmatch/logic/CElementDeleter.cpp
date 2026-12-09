/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CElementDeleter.cpp
 *  PURPOSE:     Manager for elements to be destroyed
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"

using std::list;

CElementDeleter::CElementDeleter()
{
}

void CElementDeleter::Delete(class CClientEntity* pElement)
{
    // Make sure we don't try to delete it twice
    if (pElement && !pElement->IsBeingDeleted() && !IsBeingDeleted(pElement))
    {
        // Before we do anything, fire the on-destroy event
        CLuaArguments Arguments;
        pElement->CallEvent("onClientElementDestroy", Arguments, true);

        // Add it to our list
        if (!pElement->IsBeingDeleted())
        {
            // Flag it as being deleted and unlink it from the tree/managers
            pElement->SetBeingDeleted(true);
            pElement->ClearChildren();
            pElement->SetParent(NULL);

            if (pElement->IsSmartPointer())
            {
                m_ListRawSmartPointer.push_back(pElement);
            }
            else
            {
                m_List.push_back(pElement);
                pElement->Unlink();
            }
        }
    }
}

void CElementDeleter::DeleteRecursive(class CClientEntity* pElement)
{
    // Gather a list over children (we can't use the list as it changes)
    list<CClientEntity*>            Children;
    CChildListType ::const_iterator iterCopy = pElement->IterBegin();
    for (; iterCopy != pElement->IterEnd(); ++iterCopy)
    {
        Children.push_back(*iterCopy);
    }

    // Call ourselves on each child of this to go as deep as possible and start deleting there
    list<CClientEntity*>::const_iterator iter = Children.begin();
    for (; iter != Children.end(); ++iter)
    {
        DeleteRecursive(*iter);
    }

    // At this point we're sure that this element has no more children left.
    // Add it to our list over deleting objects
    if (!pElement->IsBeingDeleted())
    {
        // Mark us as being deleted, unlink from parent and unlink from manager classes eventually
        pElement->SetBeingDeleted(true);
        pElement->SetParent(NULL);

        if (pElement->IsSmartPointer())
        {
            m_ListRawSmartPointer.push_back(pElement);
        }
        else
        {
            m_List.push_back(pElement);
            pElement->Unlink();
        }
    }
}

void CElementDeleter::DoDeleteAll()
{
    while (!m_List.empty())
    {
        CClientEntity* pEntity = m_List.front();
        m_List.pop_front();
        delete pEntity;
    }

    DoDeleteAllSmartPointers();
}

void CElementDeleter::DoDeleteAllSmartPointers()
{
    while (!m_ListRawSmartPointer.empty())
    {
        CClientEntity* pEntity = m_ListRawSmartPointer.front();
        m_ListRawSmartPointer.pop_front();
        pEntity->Unlink();
    }
}

bool CElementDeleter::IsBeingDeleted(CClientEntity* pElement)
{
    return m_List.Contains(pElement);
}

void CElementDeleter::Unreference(class CClientEntity* pElement)
{
    m_List.remove(pElement);
}

void CElementDeleter::CleanUpForVM(CLuaMain* pLuaMain)
{
    list<CClientEntity*>::const_iterator iter = m_List.begin();
    for (; iter != m_List.end(); ++iter)
        (*iter)->DeleteEvents(pLuaMain, false);
}
