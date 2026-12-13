#include "weapon_meld/game/weapon_names.h"

namespace wm {
namespace {
constexpr Address ResidentDataRva = 0x5011f00, LoadedMessageBooksRva = 0x5012dc0,
                  WeaponTablesOffset = 0x58;
constexpr UInt32 FirstWeaponMessageBook = 0x30, WeaponRowsPerType = 0x141, FirstRangedType = 11,
                 DualBladesType = 2;
constexpr Address MeleeNameOffset = 0x44, RangedNameOffset = 0x4a, DualBladesAliasKeyOffset = 0x42;
constexpr Address DualBladesRedirectKey = 0x3c38, DualBladesRedirectName = 0x3c3c,
                  MessageCountOffset = 0xd8, MessageEntriesOffset = 0xf8;
} // namespace

// Validate one bounded UTF-8 label; don't print arbitrary control bytes from a malformed resource.
// No byte-based clipping that can split a Chinese character. Empty/oversize/invalid = numeric fallback.
static bool displayable(const char* text, std::size_t length) noexcept {
    if (!text || !length || length > 160) {
        return false;
    }
    auto bytes = reinterpret_cast<const unsigned char*>(text);
    for (std::size_t offset = 0; offset < length;) {
        unsigned lead = bytes[offset++];
        if (lead < 0x80) {
            if (lead < 0x20 || lead == 0x7f) {
                return false;
            }
            continue;
        }
        if (lead < 0xc2 || lead > 0xf4) {
            return false;
        }
        unsigned continuations = 1;
        if (lead > 0xef) {
            continuations = 3;
        } else if (lead > 0xdf) {
            continuations = 2;
        }
        if (length - offset < continuations) {
            return false;
        }
        unsigned second = bytes[offset];
        if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0) ||
            (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90)) {
            return false;
        }
        if (lead == 0xc2 && second < 0xa0) {
            return false;
        }
        for (unsigned index = 0; index < continuations; ++index) {
            if ((bytes[offset++] & 0xc0) != 0x80) {
                return false;
            }
        }
    }
    return true;
}

bool matchesNameLayout(Address base, Address end) noexcept {
    return isUserAddress(base) && end > base &&
           end - base >= LoadedMessageBooksRva + 8 * (FirstWeaponMessageBook + WeaponTypeCount) &&
           matchesFingerprints(base, nameFingerprints);
}

static bool readMessageId(Address resident, Address weaponData, UInt32 type,
                          UInt32& messageId) noexcept {
    unsigned short original = 0;
    if (!read(weaponData + (type < FirstRangedType ? MeleeNameOffset : RangedNameOffset), original)) {
        return false;
    }
    messageId = original;
    if (type == DualBladesType) { // The GUI's three possible dual-blade GMD-name redirections.
        unsigned short primary;
        if (!read(weaponData + DualBladesAliasKeyOffset, primary)) {
            return false;
        }
        for (UInt32 redirect = 0; redirect < 3; ++redirect) {
            UInt32 match;
            if (!read(resident + WeaponTablesOffset + DualBladesRedirectKey + 8 * redirect, match)) {
                return false;
            }
            if (match != primary) {
                continue;
            }
            std::int32_t alternate = -1;
            if (!read(resident + WeaponTablesOffset + DualBladesRedirectName + 8 * redirect,
                      alternate)) {
                return false;
            }
            if (alternate >= 0) {
                messageId = UInt32(alternate);
            }
            break;
        }
    }

    return true;
}

static bool copyStableLabel(Address address, Address messages, Address entryAddress, Address nameBytes,
                            Label& label) noexcept {
    Label candidate{};
    for (size_t offset = 0; offset < sizeof(candidate.text); ++offset) {
        char c = 0;
        if (!read(nameBytes + offset, c)) {
            return false;
        }
        if (!c) {
            Address currentMessages = 0, currentName = 0;
            if (!displayable(candidate.text, offset) || !read(address, currentMessages) ||
                currentMessages != messages || !read(entryAddress, currentName) ||
                currentName != nameBytes) {
                return false;
            }
            label = candidate;
            return true;
        }
        candidate.text[offset] = c;
    }
    return false;
}

bool readWeaponName(Address base, NameKey key, Label& label) noexcept {
    label.text[0] = 0;
    const UInt32 type = key.weapon.type, id = key.weapon.id;
    if (key.branch >= RecipeCount || type >= WeaponTypeCount || id >= WeaponRowsPerType) {
        return false;
    }
    Address resident = 0, weaponData = 0, messages = 0, entries = 0, nameBytes = 0;
    if (!read(base + ResidentDataRva, resident) || !isUserAddress(resident) ||
        !read(resident + WeaponTablesOffset + weaponTableOffsets[type] + 8ull * id, weaponData) ||
        !isUserAddress(weaponData)) {
        return false;
    }
    UInt32 messageId = 0;
    if (!readMessageId(resident, weaponData, type, messageId)) {
        return false;
    }
    auto address = base + LoadedMessageBooksRva + 8ull * (FirstWeaponMessageBook + type);
    UInt32 count = 0;
    if (!read(address, messages) || !isUserAddress(messages) ||
        !read(messages + MessageCountOffset, count) || messageId >= count || count > 1000000 ||
        !read(messages + MessageEntriesOffset, entries) || !isUserAddress(entries) ||
        !read(entries + 8ull * messageId, nameBytes) || !isUserAddress(nameBytes)) {
        return false;
    }
    return copyStableLabel(address, messages, entries + 8ull * messageId, nameBytes, label);
}
} // namespace wm
