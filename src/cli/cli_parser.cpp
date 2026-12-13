#include "weapon_meld/cli/cli.h"
#include <charconv>
#include <cstring>

namespace wm::cli {
bool equals(const char* left, const char* right) noexcept {
    return left && right && !_stricmp(left, right);
}

UInt32 recipeScope(const char* token) noexcept {
    if (equals(token, "safi")) {
        return SafiScope;
    }
    if (equals(token, "kt")) {
        return BothKulveScopes;
    }
    if (equals(token, "kt1")) {
        return KulveCommonScope;
    }
    if (equals(token, "kt2")) {
        return KjarrScope;
    }
    return 0;
}

const char* branches(UInt32 mask) noexcept {
    switch (mask) {
    case SafiScope:
        return "safi";
    case BothKulveScopes:
        return "kt1+kt2";
    case KulveCommonScope:
        return "kt1";
    case KjarrScope:
        return "kt2";
    default:
        return "?";
    }
}

namespace {
bool decimal(const char* token, UInt32& value) noexcept {
    if (!token || !*token) {
        return false;
    }
    const char* end = token + std::strlen(token);
    auto parsed = std::from_chars(token, end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

UInt32 weaponType(const char* token) noexcept {
    for (UInt32 index = 0; index < WeaponTypeCount; ++index) {
        if (equals(token, tokens[index])) {
            return index;
        }
    }
    UInt32 number = 0;
    return decimal(token, number) && number < WeaponTypeCount ? number : AnyWeaponField;
}

void parseList(int argc, const char* const* argv, Command& result) noexcept {
    if (argc > 4 || (argc == 4 && (!decimal(argv[3], result.page) || !result.page))) {
        result.error = Error::Page;
        return;
    }
    result.op = Operation::List;
}

void parseNext(int argc, const char* const* argv, Command& result) noexcept {
    bool hasId = false, hasCount = false;
    for (int index = 3; index < argc; ++index) {
        const char* token = argv[index];
        const bool separate = equals(token, "--count");
        const bool joined = token && !_strnicmp(token, "--count=", 8);
        if (separate || joined) {
            const char* value = nullptr;
            if (joined) {
                value = token + 8;
            } else if (++index < argc) {
                value = argv[index];
            }
            if (hasCount || !decimal(value, result.count) || !result.count) {
                result.error = Error::Count;
                return;
            }
            hasCount = true;
            continue;
        }
        if (hasId || !decimal(token, result.target.id) || result.target.id > MaxWeaponId) {
            result.error = Error::Id;
            return;
        }
        hasId = true;
    }
    result.op = Operation::Next;
}
} // namespace

Command parse(int argc, const char* const* argv) noexcept {
    Command result;
    if (argc == 0) {
        result.op = Operation::Help;
        return result;
    }
    if (!argv || !argv[0]) {
        return result;
    }
    const auto first = argv[0];
    if (argc == 1) {
        if (equals(first, "help") || equals(first, "?")) {
            result.op = Operation::Help;
        } else if (equals(first, "status")) {
            result.op = Operation::Status;
        } else if (equals(first, "off")) {
            result.op = Operation::Off;
        }
        if (result.op != Operation::Bad) {
            return result;
        }
    }
    result.scope = recipeScope(first);
    if (!result.scope) {
        result.error = Error::Scope;
        return result;
    }
    const char* action = argc > 1 ? argv[1] : "help";
    if (argc <= 2 && equals(action, "help")) {
        result.op = Operation::Help;
        return result;
    }
    if (equals(action, "watch")) {
        if (argc == 2) {
            result.op = Operation::Watch;
        }
        return result;
    }
    const bool list = equals(action, "list");
    if (!list && !equals(action, "next")) {
        return result;
    }
    if (list && argc == 2) {
        result.op = Operation::List;
        return result;
    }
    if (argc < 3 || (result.target.type = weaponType(argv[2])) == AnyWeaponField) {
        result.error = Error::Weapon;
        return result;
    }
    if (list) {
        parseList(argc, argv, result);
    } else {
        parseNext(argc, argv, result);
    }
    return result;
}
} // namespace wm::cli
