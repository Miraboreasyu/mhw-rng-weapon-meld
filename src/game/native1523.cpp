#include "weapon_meld/game/native1523.h"

namespace wm {
namespace {
constexpr Address MelderModeOffset = 0x28f4, SelectedRowOffset = 0x2904, RecipeRowsOffset = 0x8858,
                  BatchCountOffset = 0xa678, GeneratedCountOffset = 0x8988;
}

bool matchesGameBuild(Address base, Address end) noexcept {
    return isUserAddress(base) && end > base && end - base >= 0x5012ab8 + sizeof(Address) &&
           matchesFingerprints(base, controlFingerprints);
}

bool readRecipeKey(Address base, UInt32 branchIndex, UInt32& key) noexcept {
    return branchIndex < 3 && read(base + RecipeTableRva + branchIndex * 16, key) && key != 0;
}

namespace {
struct ResourceTable {
    Address rows = 0;
    UInt32 count = 0;
};

bool readResourceTable(Address base, UInt32 tableRva, UInt32 expectedVtable, UInt32 capacity,
                       ResourceTable& tableView) noexcept {
    Address object = 0, vtable = 0;
    return read(base + tableRva, object) && isUserAddress(object) && read(object, vtable) &&
           vtable == base + expectedVtable && read(object + 0xb8, tableView.count) && tableView.count &&
           tableView.count <= capacity && read(object + 0xc8, tableView.rows) &&
           isUserAddress(tableView.rows);
}

bool readResourceRow(Address base, const ResourceTable& tableView, unsigned index,
                     UInt32 expectedVtable, Address& record) noexcept {
    Address vtable = 0;
    return index < tableView.count && read(tableView.rows + 8ull * index, record) &&
           isUserAddress(record) && read(record, vtable) && vtable == base + expectedVtable;
}

bool readGradeWeights(Address base, const PoolLayout& layout, const ResourceTable& grades, UInt32 key,
                      WeaponPool& pool) noexcept {
    // Vanilla retains the last row matching the recipe key.
    Address match = 0;
    for (UInt32 index = 0; index < grades.count; ++index) {
        Address record;
        UInt32 candidateKey;
        if (!readResourceRow(base, grades, index, layout.gradeRowVtable, record) ||
            !read(record + layout.key, candidateKey)) {
            return false;
        }
        if (candidateKey == key) {
            match = record;
        }
    }
    if (!match) {
        return false;
    }
    pool.gradeCount = layout.grades;
    for (UInt32 grade = 0; grade < pool.gradeCount; ++grade) {
        if (!read(match + layout.gradeWeightsOffset + grade * 4, pool.gradeWeights[grade])) {
            return false;
        }
    }

    return true;
}
} // namespace

bool readPool(Address base, UInt32 branchIndex, UInt32 key, WeaponPool& pool) {
    UInt32 currentKey = 0;
    if (!readRecipeKey(base, branchIndex, currentKey) || key != currentKey) {
        return false;
    }
    const auto& layout = branchIndex ? KulveLayout : SafiLayout;
    ResourceTable grades, weapons;
    if (!readResourceTable(base, layout.gradeTable, layout.gradeTableVtable, 512, grades) ||
        !readResourceTable(base, layout.weaponTable, layout.weaponTableVtable, MaxWeaponRows,
                           weapons)) {
        return false;
    }
    if (!readGradeWeights(base, layout, grades, key, pool)) {
        return false;
    }
    pool.rows.clear();
    pool.rows.reserve(weapons.count);
    for (UInt32 index = 0; index < weapons.count; ++index) {
        Address record;
        WeightedWeapon entry;
        if (!readResourceRow(base, weapons, index, layout.weaponRowVtable, record) ||
            !read(record + layout.type, entry.weapon.type) ||
            !read(record + layout.id, entry.weapon.id)) {
            return false;
        }
        for (UInt32 grade = 0; grade < pool.gradeCount; ++grade) {
            if (!read(record + layout.weaponWeightsOffset + grade * 4, entry.gradeWeights[grade])) {
                return false;
            }
        }
        pool.rows.push_back(entry);
    }
    return true;
}

namespace {
// These registers identify the exact private stack RNG and result slot in the melder's producer.
bool matchesProducerFrame(const MhwRngDrawContext& draw, Address base) noexcept {
    const auto& regs = *draw.callerRegs;
    const Address melder = regs.rdi;
    const UInt32 maxSlot = 2;
    return regs.callerRip == base + MeldDrawReturnRva && regs.r13 < RecipeCount &&
           regs.rbp <= maxSlot && regs.r15 == regs.rbp && regs.rsi == 2 * regs.rbp &&
           isUserAddress(melder) && regs.r12 == melder + 16 * regs.rbp && regs.r14 == regs.r12 &&
           isUserAddress(regs.callerRsp) && draw.rngInstance == regs.callerRsp + 0x38;
}
} // namespace

bool readSlot(const MhwRngDrawContext* draw, Address base, MeldSlot& slot) noexcept {
    if (!draw || draw->structSize < offsetof(MhwRngDrawContext, vanillaValue0) + sizeof(UInt32) ||
        draw->exeBase != base || draw->callSiteRva != MeldDrawReturnRva ||
        draw->origReturnRva != MeldDrawReturnRva || draw->sourceKind != kMhwRngSrcMtNrandPrivate ||
        draw->needTwoValues || !(draw->callFlags & kMhwRngDrawFlagHasRegs) || !draw->callerRegs ||
        !matchesProducerFrame(*draw, base)) {
        return false;
    }
    const auto& regs = *draw->callerRegs;
    const Address melder = regs.rdi;
    UInt32 mode = 0, selectedRow = 0, branch = AnyWeaponField, key = 0;
    constexpr UInt32 WeaponMeldingMode = 6;
    if (!read(melder + MelderModeOffset, mode) || mode != WeaponMeldingMode ||
        !read(melder + SelectedRowOffset, selectedRow) || selectedRow >= RecipeCount ||
        !read(melder + RecipeRowsOffset + 24 * selectedRow, branch) || branch != regs.r13 ||
        !readRecipeKey(base, branch, key) || key != regs.rbx) {
        return false;
    }
    UInt32 batchSize = 0, generated = 0;
    constexpr UInt32 MaxBatchSize = 3;
    if (!read(melder + BatchCountOffset, batchSize) || !batchSize || batchSize > MaxBatchSize ||
        regs.rbp >= batchSize || !read(melder + GeneratedCountOffset, generated) ||
        generated != regs.rbp) {
        return false;
    }
    slot = {branch, key, static_cast<UInt32>(regs.rbp)};
    return true;
}
} // namespace wm
