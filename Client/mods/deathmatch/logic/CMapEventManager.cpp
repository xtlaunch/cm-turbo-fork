/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *               (Shared logic for modifications)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/shared_logic/CMapEventManager.cpp
 *  PURPOSE:     Map event manager class
 *
 *****************************************************************************/

#include "StdInc.h"
bool g_bAllowAspectRatioAdjustment = false;

static void CmlPushEventElement(lua_State* L, CLuaMain* pVM, CClientEntity* pElement)
{
    if (pElement)
    {
        if (pElement->IsBeingDeleted())
        {
            lua_pushboolean(L, false);
            return;
        }
        ElementID ID = pElement->GetID();
        if (ID != INVALID_ELEMENT_ID)
        {
            lua_pushobject(L, pVM->IsOOPEnabled() ? CLuaClassDefs::GetEntityClass(pElement) : NULL, (void*)reinterpret_cast<unsigned int*>(ID.Value()));
            return;
        }
    }
    lua_pushnil(L);
}

static void CmlPushEventResource(lua_State* L, CLuaMain* pVM, CResource* pResource)
{
    lua_pushobject(L, pVM->IsOOPEnabled() ? CLuaClassDefs::GetResourceClass(pResource) : NULL, (void*)reinterpret_cast<unsigned int*>(pResource->GetScriptID()));
}

CMapEventManager::CMapEventManager()
{
    m_bIteratingList = false;
    m_bHasEvents = false;
}

CMapEventManager::~CMapEventManager()
{
    // If this happens while we're iterating the list, we're screwed
    dassert(!m_bIteratingList);

    // This should always be empty when m_bIteratingList is false
    dassert(m_TrashCan.empty());

    // Delete all eventhandlers
    DeleteAll();
}

bool CMapEventManager::Add(CLuaMain* pLuaMain, const char* szName, const CLuaFunctionRef& iLuaFunction, bool bPropagated, EEventPriorityType eventPriority,
                           float fPriorityMod)
{
    // Check for max name length
    if (strlen(szName) <= MAPEVENT_MAX_LENGTH_NAME)
    {
        // Make a new event
        CMapEvent* pEvent = new CMapEvent(pLuaMain, szName, iLuaFunction, bPropagated, eventPriority, fPriorityMod);

        // Add now
        AddInternal(pEvent);

        m_bHasEvents = true;
        return true;
    }
    return false;
}

bool CMapEventManager::Delete(CLuaMain* pLuaMain, const char* szName, const CLuaFunctionRef& iLuaFunction)
{
    // Delete all the events with matching names
    bool bRemovedSomeone = false;

    EventsIter iter = m_EventsMap.begin();
    while (iter != m_EventsMap.end())
    {
        CMapEvent* pMapEvent = iter->second;

        // Matching VM?
        if (pLuaMain == pMapEvent->GetVM())
        {
            // If name supplied, check name and function
            if (!szName || ((strcmp(pMapEvent->GetName(), szName) == 0) && (pMapEvent->GetLuaFunction() == iLuaFunction)))
            {
                // Not alredy being destroyed?
                if (!pMapEvent->IsBeingDestroyed())
                {
                    // Are we in an event handler?
                    if (m_bIteratingList)
                    {
                        // Put it in the trashcan
                        pMapEvent->SetBeingDestroyed(true);
                        m_TrashCan.push_back(pMapEvent);

                        // Remember that we deleted something
                        bRemovedSomeone = true;
                    }
                    else
                    {
                        // Delete the object
                        delete pMapEvent;

                        // Remove from list and remember that we deleted something
                        m_EventsMap.erase(iter++);
                        bRemovedSomeone = true;
                        continue;
                    }
                }
            }
        }

        // Increment iterator
        ++iter;
    }

    m_bHasEvents = !m_EventsMap.empty();

    // Return whether we actually destroyed someone or not
    return bRemovedSomeone;
}

void CMapEventManager::DeleteAll()
{
    // Delete all the events
    EventsIter iter = m_EventsMap.begin();
    while (iter != m_EventsMap.end())
    {
        CMapEvent* pMapEvent = iter->second;

        // Delete it if it's not already being destroyed
        if (!pMapEvent->IsBeingDestroyed())
        {
            delete pMapEvent;
            m_EventsMap.erase(iter++);
        }
        else
            ++iter;
    }
    m_bHasEvents = !m_EventsMap.empty();
}

bool CMapEventManager::Call(const char* szName, const CLuaArguments& Arguments, class CClientEntity* pSource, class CClientEntity* pThis)
{
    // Check if no events
    if (!m_bHasEvents)
        return false;

    // Check if no events with a name match
    EventsIterPair itPair = m_EventsMap.equal_range(szName);
    if (itPair.first == itPair.second)
        return false;

    TIMEUS  startTimeCall = GetTimeUs();
    SString strStatus;

    const bool bCmlProf = CmlProfOn();
    const int  iCmlProfSection = bCmlProf && (!strcmp(szName, "onClientRender") || !strcmp(szName, "onClientPreRender") || !strcmp(szName, "onClientHUDRender"))
                                     ? CML_PROF_LUA_RENDER
                                     : CML_PROF_LUA_EVENT;

    // Check for multi-threading slipups
    assert(IsMainThread());

    // Call all the events with matching names
    bool bCalled = false;
    bool bIsAlreadyIterating = m_bIteratingList;
    m_bIteratingList = true;

    // Copy the results into a array in case m_EventsMap is modified during the call
    std::vector<CMapEvent*> matchingEvents;
    matchingEvents.reserve(8);
    for (EventsIter iter = itPair.first; iter != itPair.second; ++iter)
        matchingEvents.push_back(iter->second);

    for (std::vector<CMapEvent*>::iterator iter = matchingEvents.begin(); iter != matchingEvents.end(); ++iter)
    {
        CMapEvent* pMapEvent = *iter;

        // If it's not being destroyed
        if (!pMapEvent->IsBeingDestroyed())
        {
            // Compare the names
            dassert(strcmp(pMapEvent->GetName(), szName) == 0);
            {
                // Call if propagated?
                if (pSource == pThis || pMapEvent->IsPropagated())
                {
                    // Grab the current VM
                    lua_State* pState = pMapEvent->GetVM()->GetVM();

                    LUA_CHECKSTACK(pState, 1);  // Ensure some room

#if MTA_DEBUG
                    int luaStackPointer = lua_gettop(pState);
#endif

                    const bool   timingActive = CClientPerfStatLuaTiming::GetSingleton()->IsActive();
                    const TIMEUS startTime = timingActive ? GetTimeUs() : 0;

                    // Aspect ratio adjustment bodges
                    if (pMapEvent->ShouldAllowAspectRatioAdjustment())
                    {
                        g_bAllowAspectRatioAdjustment = true;
                        if (pMapEvent->ShouldForceAspectRatioAdjustment())
                            g_pCore->GetGraphics()->SetAspectRatioAdjustmentEnabled(true);
                    }

                    // Record event for the crash dump writer
                    static bool bEnabled = (g_pCore->GetDiagnosticDebug() == EDiagnosticDebug::LUA_TRACE_0000);
                    if (bEnabled)
                        g_pCore->LogEvent(0, "Lua Event", pMapEvent->GetVM()->GetScriptName(), szName);

                    CDebugHookManager* pHooks = g_pClientGame->GetDebugHookManager();
                    if (pHooks->HasPreEventFunctionHooks() && !pHooks->OnPreEventFunction(szName, Arguments, pSource, nullptr, pMapEvent))
                        continue;

                    if (bCmlProf)
                        g_pCore->CmlProfBegin(iCmlProfSection, pMapEvent->GetVM()->CmlProfTag());

                    CLuaMain*  pTopLuaMain = g_pClientGame->GetScriptDebugging()->GetTopLuaMain();
                    CResource* pSourceResource = pTopLuaMain ? pTopLuaMain->GetResource() : NULL;
                    CLuaMain*  pVM = pMapEvent->GetVM();
                    const int  iTop = lua_gettop(pState);
                    const int  iGlobalsRef = pVM->GetEventHandlerGlobalsFuncRef();
                    LUA_CHECKSTACK(pState, 8 + Arguments.Count());

                    if (iGlobalsRef > 0)
                    {
                        lua_getref(pState, iGlobalsRef);
                        lua_getref(pState, pMapEvent->GetLuaFunction().ToInt());
                        if (!lua_isnil(pState, -1))
                        {
                            CmlPushEventElement(pState, pVM, pSource);
                            CmlPushEventElement(pState, pVM, pThis);
                            if (pSourceResource)
                            {
                                CmlPushEventResource(pState, pVM, pSourceResource);
                                CmlPushEventElement(pState, pVM, pSourceResource->GetResourceDynamicEntity());
                            }
                            else
                            {
                                lua_pushnil(pState);
                                lua_pushnil(pState);
                            }
                            lua_pushstring(pState, szName);
                            Arguments.PushArguments(pState);

                            const TIMEUS fnStart = timingActive ? GetTimeUs() : 0;
                            pVM->ResetInstructionCount();
                            const int iRet = pVM->PCall(pState, 6 + Arguments.Count(), 0, 0);
                            if (iRet == LUA_ERRRUN || iRet == LUA_ERRMEM)
                                g_pClientGame->GetScriptDebugging()->LogPCallError(pState, ConformResourcePath(lua_tostring(pState, -1)));
                            else if (timingActive)
                                CClientPerfStatLuaTiming::GetSingleton()->UpdateLuaTiming(pVM, pVM->GetFunctionTag(pMapEvent->GetLuaFunction().ToInt()),
                                                                                          GetTimeUs() - fnStart);
                        }
                        lua_settop(pState, iTop);
                    }
                    else
                    {
                        lua_getglobal(pState, "source");
                        lua_getglobal(pState, "this");
                        lua_getglobal(pState, "sourceResource");
                        lua_getglobal(pState, "sourceResourceRoot");
                        lua_getglobal(pState, "eventName");

                        CmlPushEventElement(pState, pVM, pSource);
                        lua_setglobal(pState, "source");
                        CmlPushEventElement(pState, pVM, pThis);
                        lua_setglobal(pState, "this");
                        if (pSourceResource)
                        {
                            CmlPushEventResource(pState, pVM, pSourceResource);
                            lua_setglobal(pState, "sourceResource");
                            CmlPushEventElement(pState, pVM, pSourceResource->GetResourceDynamicEntity());
                            lua_setglobal(pState, "sourceResourceRoot");
                        }
                        else
                        {
                            lua_pushnil(pState);
                            lua_setglobal(pState, "sourceResource");
                            lua_pushnil(pState);
                            lua_setglobal(pState, "sourceResourceRoot");
                        }
                        lua_pushstring(pState, szName);
                        lua_setglobal(pState, "eventName");

                        pMapEvent->Call(Arguments);

                        lua_settop(pState, iTop + 5);
                        lua_pushvalue(pState, iTop + 1);
                        lua_setglobal(pState, "source");
                        lua_pushvalue(pState, iTop + 2);
                        lua_setglobal(pState, "this");
                        lua_pushvalue(pState, iTop + 3);
                        lua_setglobal(pState, "sourceResource");
                        lua_pushvalue(pState, iTop + 4);
                        lua_setglobal(pState, "sourceResourceRoot");
                        lua_pushvalue(pState, iTop + 5);
                        lua_setglobal(pState, "eventName");
                        lua_settop(pState, iTop);
                    }
                    bCalled = true;

                    if (pHooks->HasPostEventFunctionHooks())
                        pHooks->OnPostEventFunction(szName, Arguments, pSource, nullptr, pMapEvent);

                    if (bCmlProf)
                        g_pCore->CmlProfEnd();

#if MTA_DEBUG
                    assert(lua_gettop(pState) == luaStackPointer);
#endif

                    // Aspect ratio adjustment bodges
                    if (pMapEvent->ShouldAllowAspectRatioAdjustment())
                    {
                        g_pCore->GetGraphics()->SetAspectRatioAdjustmentEnabled(false);
                        g_bAllowAspectRatioAdjustment = false;
                    }

                    if (timingActive)
                    {
                        TIMEUS deltaTimeUs = GetTimeUs() - startTime;

                        if (deltaTimeUs > 3000)
                            if (IS_TIMING_CHECKPOINTS())
                                strStatus += SString(" (%s %d ms)", pMapEvent->GetVM()->GetScriptName(), deltaTimeUs / 1000);

                        CClientPerfStatLuaTiming::GetSingleton()->UpdateLuaTiming(pMapEvent->GetVM(), szName, deltaTimeUs);
                    }
                }
            }
        }
    }

    // Clean out the trash if we're no longer calling events.
    if (!bIsAlreadyIterating)
    {
        TakeOutTheTrash();

        // We're no longer iterating the list
        m_bIteratingList = false;
    }

    if (IS_TIMING_CHECKPOINTS())
    {
        TIMEUS deltaTimeUs = GetTimeUs() - startTimeCall;
        if (deltaTimeUs > 5000)
            TIMING_DETAIL(SString("CMapEventManager::Call ( %s, ... ) took %d ms ( %s )", szName, deltaTimeUs / 1000, *strStatus));
    }

    // Return whether we called atleast one func or not
    return bCalled;
}

void CMapEventManager::TakeOutTheTrash()
{
    // Loop through our trashcan deleting every item
    std::list<CMapEvent*>::const_iterator iterTrash = m_TrashCan.begin();
    for (; iterTrash != m_TrashCan.end(); iterTrash++)
    {
        CMapEvent* pMapEvent = *iterTrash;

        // Remove from the eventhandler list
        EventsIter iterMap = m_EventsMap.begin();
        while (iterMap != m_EventsMap.end())
        {
            if (pMapEvent == iterMap->second)
                m_EventsMap.erase(iterMap++);
            else
                ++iterMap;
        }

        // Delete it
        delete pMapEvent;
    }

    m_bHasEvents = !m_EventsMap.empty();

    // Clear the trashcan
    m_TrashCan.clear();
}

bool CMapEventManager::HandleExists(CLuaMain* pLuaMain, const char* szName, const CLuaFunctionRef& iLuaFunction)
{
    // Return true if we find an event which matches the handle
    EventsIterPair itPair = m_EventsMap.equal_range(szName);
    for (EventsIter iter = itPair.first; iter != itPair.second; ++iter)
    {
        CMapEvent* pMapEvent = iter->second;

        // Is it not being destroyed?
        if (!pMapEvent->IsBeingDestroyed())
        {
            // Same lua main?
            if (pMapEvent->GetVM() == pLuaMain)
            {
                // Same name?
                dassert(strcmp(pMapEvent->GetName(), szName) == 0);
                {
                    // Same lua function?
                    if (pMapEvent->GetLuaFunction() == iLuaFunction)
                    {
                        // It exists
                        return true;
                    }
                }
            }
        }
    }

    // Doesn't exist
    return false;
}

void CMapEventManager::AddInternal(CMapEvent* pEvent)
{
    // Find place to insert
    EventsIterPair itPair = m_EventsMap.equal_range(pEvent->GetName());
    EventsIter     iter;
    for (iter = itPair.first; iter != itPair.second; ++iter)
    {
        if (pEvent->IsHigherPriorityThan(iter->second))
            break;
    }
    // Do insert
    m_EventsMap.insert(iter, std::pair<SString, CMapEvent*>(pEvent->GetName(), pEvent));
}

void CMapEventManager::GetHandles(CLuaMain* pLuaMain, const char* szName, lua_State* luaVM)
{
    unsigned int   uiIndex = 0;
    EventsIterPair itPair = m_EventsMap.equal_range(szName);
    for (EventsIter iter = itPair.first; iter != itPair.second; ++iter)
    {
        CMapEvent* pMapEvent = iter->second;

        // Is it not being destroyed?
        if (!pMapEvent->IsBeingDestroyed())
        {
            // Same lua main?
            if (pMapEvent->GetVM() == pLuaMain)
            {
                // Same name?
                dassert(strcmp(pMapEvent->GetName(), szName) == 0);
                {
                    lua_pushnumber(luaVM, ++uiIndex);
                    lua_getref(luaVM, pMapEvent->GetLuaFunction().ToInt());
                    lua_settable(luaVM, -3);
                }
            }
        }
    }
}
