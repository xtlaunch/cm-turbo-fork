/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Client/mods/deathmatch/logic/CFileReader.cpp
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include <StdInc.h>
#include <fstream>

CFileReader::CFileReader()
{
    m_u32BytesReadFromBuffer = 0;
}

void CFileReader::FreeFileReaderMemory()
{
    SString().swap(m_buffer);
    m_u32BytesReadFromBuffer = 0;
}

void CFileReader::ReadBytes(void* pDestination, const std::uint32_t u32BytesToRead)
{
    if (u32BytesToRead > GetRemainingBytesCount())
    {
        memset(pDestination, 0, u32BytesToRead);
        m_bCmlOverrun = true;
        m_u32BytesReadFromBuffer = static_cast<std::uint32_t>(m_buffer.size());
        return;
    }
    memcpy(pDestination, m_buffer.data() + m_u32BytesReadFromBuffer, u32BytesToRead);
    m_u32BytesReadFromBuffer += u32BytesToRead;
}

void CFileReader::ReadBytesCapped(void* pDestination, const std::uint32_t u32DestinationSize, const std::uint32_t u32BytesToRead)
{
    if (u32BytesToRead > u32DestinationSize)
    {
        ReadBytes(pDestination, u32DestinationSize);
        SkipBytes(u32BytesToRead - u32DestinationSize);
        return;
    }
    ReadBytes(pDestination, u32BytesToRead);
}

void CFileReader::ReadStringNullTerminated(char* pDestination, const std::uint32_t u32BytesToRead)
{
    if (u32BytesToRead == 0)
        return;
    ReadBytes(pDestination, u32BytesToRead);
    *(pDestination + (u32BytesToRead - 1)) = '\0';
}

void CFileReader::ReadStringCapped(char* pDestination, const std::uint32_t u32DestinationSize, const std::uint32_t u32BytesToRead)
{
    if (u32DestinationSize == 0)
        return;
    pDestination[0] = '\0';
    if (u32BytesToRead == 0)
        return;
    const std::uint32_t u32Copy = u32BytesToRead < u32DestinationSize ? u32BytesToRead : u32DestinationSize;
    ReadBytes(pDestination, u32Copy);
    if (u32BytesToRead > u32Copy)
        SkipBytes(u32BytesToRead - u32Copy);
    pDestination[u32Copy - 1] = '\0';
}

void CFileReader::SkipBytes(const std::uint32_t u32BytesToSkip)
{
    if (u32BytesToSkip > GetRemainingBytesCount())
    {
        m_bCmlOverrun = true;
        m_u32BytesReadFromBuffer = static_cast<std::uint32_t>(m_buffer.size());
        return;
    }
    m_u32BytesReadFromBuffer += u32BytesToSkip;
}

bool CFileReader::LoadFromFile(SString filePath) noexcept
{
    m_bCmlOverrun = false;
    return FileLoad(std::nothrow, filePath, m_buffer);
}

bool CFileReader::LoadFromBuffer(SString buffer) noexcept
{
    m_bCmlOverrun = false;
    m_buffer.swap(buffer);
    return true;
}
