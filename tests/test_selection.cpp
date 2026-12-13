#include "test_support.h"

namespace wm::test {
// Independent scalar rendition: walk sparse source rows in original order (no prefix tables).
Weapon scalarWeapon(const WeaponPool& pool, UInt32 seed) {
    UInt32 key = seed ^ 0x665926ca, x = 123456789u * key, y = 362436069u * key, z = 521288629u * key,
           w = 88675123u * key;
    auto step = [&]() {
        UInt32 value = (x << 15) ^ x;
        x = y;
        y = z;
        z = w;
        UInt32 mixed = value ^ (w >> 17);
        w ^= (mixed >> 4) ^ value;
        return w;
    };
    UInt32 weightTotal = 0;
    for (UInt32 grade = 0; grade < pool.gradeCount; ++grade) {
        weightTotal += pool.gradeWeights[grade];
    }
    if (!weightTotal) {
        return {};
    }
    UInt32 draw = step() % weightTotal, grade = 0;
    while (draw >= pool.gradeWeights[grade]) {
        draw -= pool.gradeWeights[grade++];
    }
    weightTotal = 0;
    for (auto& value : pool.rows) {
        weightTotal += value.gradeWeights[grade];
    }
    if (!weightTotal) {
        return {};
    }
    draw = step() % weightTotal;
    for (auto& value : pool.rows) {
        if (draw < value.gradeWeights[grade]) {
            return value.weapon;
        }
        draw -= value.gradeWeights[grade];
    }
    return {};
}

WeaponPool samplePool(UInt32 gradeCount) {
    WeaponPool pool;
    pool.gradeCount = gradeCount;
    pool.gradeWeights[0] = 11;
    pool.gradeWeights[2] = 19;
    pool.gradeWeights[gradeCount - 1] = 8;
    for (UInt32 index = 0; index < 5; ++index) {
        WeightedWeapon row;
        row.weapon = {index % 3, 100 + index};
        row.gradeWeights[0] = index;
        row.gradeWeights[2] = (index % 2) * 3;
        row.gradeWeights[gradeCount - 1] = 7 - index;
        pool.rows.push_back(row);
    }
    return pool;
}

void testSelection() {
    for (UInt32 gradeCount : {5u, 15u}) {
        WeaponPool pool = samplePool(gradeCount);
        SelectionPlan plan;
        CHECK(plan.build(pool));
        for (UInt32 seedIndex = 0; seedIndex < 8192; ++seedIndex) {
            auto expected = scalarWeapon(pool, seedIndex * 0x123457u),
                 actual = plan.weaponForDraw(seedIndex * 0x123457u);
            CHECK(expected.type == actual.type && expected.id == actual.id);
        }
        UInt32 seed;
        Weapon hit;
        CHECK(plan.search(0, {1, 104}, seed, hit) && scalarWeapon(pool, seed).id == 104);
        CHECK(!plan.search(0, {3, 700}, seed, hit));
        CHECK(!plan.search(0, {1, 104}, seed, hit, 0));
        auto natural = plan.weaponForDraw(0xfec01234);
        CHECK(plan.search(0xfec01234, natural, seed, hit) && seed == 0xfec01234);
        pool.rows[0].weapon.type = 15;
        CHECK(!plan.build(pool));
        pool = samplePool(gradeCount);
        pool.gradeWeights[0] = AnyWeaponField;
        CHECK(!plan.build(pool));
        pool = samplePool(gradeCount);
        pool.rows[0].gradeWeights[2] = AnyWeaponField;
        CHECK(!plan.build(pool));
    }
}

} // namespace wm::test
