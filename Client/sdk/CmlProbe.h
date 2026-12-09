#pragma once

#include <windows.h>
#include <cstddef>
#include <cstdint>

__declspec(noinline) inline bool CmlProbeReadable(const void* pointer, std::size_t size)
{
    const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(pointer);
    if (address < 0x10000 || size == 0 || address + size < address)
        return false;
    __try
    {
        const volatile char* bytes = static_cast<const volatile char*>(pointer);
        volatile char        probe = bytes[0];
        probe = bytes[size - 1];
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR || GetExceptionCode() == EXCEPTION_GUARD_PAGE
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}
