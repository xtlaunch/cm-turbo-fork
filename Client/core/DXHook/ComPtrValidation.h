#pragma once

#include "StdInc.h"
#include <CmlProbe.h>

namespace ComPtrValidation
{
    enum class ValidationMode
    {
        Default,
        ForceRefresh,
    };

    inline void Invalidate(const void*) {}

    inline bool Validate(const void* pointer)
    {
        if (!pointer)
            return true;
        if (!CmlProbeReadable(pointer, sizeof(void*)))
            return false;
        return CmlProbeReadable(*static_cast<void* const*>(pointer), sizeof(void*) * 3);
    }
}

template <typename T>
bool IsValidComInterfacePointer(T* pointer, ComPtrValidation::ValidationMode = ComPtrValidation::ValidationMode::Default)
{
    return ComPtrValidation::Validate(pointer);
}
