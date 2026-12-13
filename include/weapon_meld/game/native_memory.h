#pragma once
#include "weapon_meld/rng/weapon_pool.h"
#include <windows.h>
#include <cstring>
#include <cstddef>

namespace wm {
using Address = std::uintptr_t;

inline bool isUserAddress(Address p) noexcept {
    return p >= 0x10000 && p < 0x00007fffffff0000ULL;
}

template <class T> bool read(Address address, T& destination) noexcept {
    if (!isUserAddress(address)) {
        return false;
    }
    __try {
        std::memcpy(&destination, reinterpret_cast<const void*>(address), sizeof destination);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct CodeFingerprint {
    UInt32 rva, length, hash;
};

template <size_t Count>
bool matchesFingerprints(Address base, const CodeFingerprint (&expected)[Count]) noexcept {
    for (const auto& region : expected) {
        UInt32 hash = 2166136261u;
        for (UInt32 offset = 0; offset < region.length; ++offset) {
            unsigned char byte;
            if (!read(base + region.rva + offset, byte)) {
                return false;
            }
            hash = (hash ^ byte) * 16777619u;
        }
        if (hash != region.hash) {
            return false;
        }
    }
    return true;
}
} // namespace wm
