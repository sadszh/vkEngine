#pragma once

#include <interop/interop.hpp>
#include <new>
#include <utility>

namespace vke_interop
{
    // Each handle owns one copy of the subsystem's strong reference.
    struct NativeReference
    {
        virtual ~NativeReference() = default;
    };

    template <typename Owner>
    struct SharedReference final : NativeReference
    {
        const Owner owner;

        explicit SharedReference(Owner value) : owner(std::move(value)) {}

        const Owner &operator*() const { return owner; }
        const Owner *operator->() const { return &owner; }

        static SharedReference *Create(Owner value)
        {
            return value == nullptr ? nullptr : new (std::nothrow) SharedReference(std::move(value));
        }
    };

    inline void VKE_INTEROP_CDECL ReleaseNativeReference(NativeReference *reference)
    {
        delete reference;
    }
}
