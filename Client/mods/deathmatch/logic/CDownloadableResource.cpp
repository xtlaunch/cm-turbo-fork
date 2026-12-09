/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CDownloadableResource.cpp
 *  PURPOSE:     Downloadable resource interface
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include <StdInc.h>

static bool    s_bChecksumBatchActive = false;
static int64_t s_checksumBatchAccumMs = 0;
static bool    s_bDeferChecksum = false;

void CDownloadableResource::SetDeferChecksum(bool bDefer)
{
    s_bDeferChecksum = bDefer;
}

int64_t CDownloadableResource::ChecksumBudgetLeftMs()
{
    if (!s_bChecksumBatchActive)
        return 5000;
    return s_checksumBatchAccumMs >= 5000 ? 0 : 5000 - s_checksumBatchAccumMs;
}

void CDownloadableResource::AddChecksumTimeMs(int64_t iMs)
{
    if (s_bChecksumBatchActive)
        s_checksumBatchAccumMs += iMs;
}

void CDownloadableResource::BeginChecksumBatch()
{
    if (!s_bChecksumBatchActive)
    {
        s_bChecksumBatchActive = true;
        s_checksumBatchAccumMs = 0;
    }
}

void CDownloadableResource::EndChecksumBatch()
{
    s_bChecksumBatchActive = false;
    s_checksumBatchAccumMs = 0;
}

CDownloadableResource::CDownloadableResource(CResource* pResource, eResourceType resourceType, const char* szName, const char* szNameShort, uint uiDownloadSize,
                                             CChecksum serverChecksum, bool bAutoDownload)
{
    m_pResource = pResource;
    m_resourceType = resourceType;
    m_strName = szName;
    m_strNameShort = szNameShort;
    m_ServerChecksum = serverChecksum;
    m_bAutoDownload = bAutoDownload;
    m_bInDownloadQueue = false;
    m_bDownloaded = false;
    m_uiDownloadSize = uiDownloadSize;
    m_uiHttpServerIndex = 0;
    m_bModifedByScript = false;
    m_bClientChecksumVerified = false;

    if (!s_bDeferChecksum)
        GenerateClientChecksum();
    g_pClientGame->GetResourceManager()->OnAddResourceFile(this);
}

CDownloadableResource::~CDownloadableResource()
{
    g_pClientGame->GetResourceFileDownloadManager()->OnRemoveResourceFile(this);
    g_pClientGame->GetResourceManager()->OnRemoveResourceFile(this);
}

bool CDownloadableResource::DoesClientAndServerChecksumMatch()
{
    return !m_bClientChecksumVerified || (m_LastClientChecksum == m_ServerChecksum);
}

CChecksum CDownloadableResource::GenerateClientChecksum()
{
    constexpr int64_t BATCH_BUDGET_MS = 5000;

    if (s_bChecksumBatchActive && s_checksumBatchAccumMs >= BATCH_BUDGET_MS)
    {
        m_LastClientChecksum = CChecksum();
        m_bClientChecksumVerified = false;
        return m_LastClientChecksum;
    }

    long long startMs = GetTickCount64_();
    m_LastClientChecksum = CChecksum::GenerateChecksumFromFileUnsafe(m_strName);
    m_bClientChecksumVerified = true;

    if (s_bChecksumBatchActive)
        s_checksumBatchAccumMs += GetTickCount64_() - startMs;

    return m_LastClientChecksum;
}

CChecksum CDownloadableResource::GenerateClientChecksum(CBuffer& outFileData)
{
    if (outFileData.LoadFromFile(m_strName))
        m_LastClientChecksum = CChecksum::GenerateChecksumFromBuffer(outFileData.GetData(), outFileData.GetSize());
    else
        m_LastClientChecksum = CChecksum();

    m_bClientChecksumVerified = true;

    return m_LastClientChecksum;
}

CChecksum CDownloadableResource::GetLastClientChecksum()
{
    return m_LastClientChecksum;
}

CChecksum CDownloadableResource::GetServerChecksum()
{
    return m_ServerChecksum;
}

int CDownloadableResource::GetDownloadPriorityGroup()
{
    return m_pResource->GetDownloadPriorityGroup();
}
