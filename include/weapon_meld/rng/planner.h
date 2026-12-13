#pragma once
#include "weapon_meld/rng/weapon_pool.h"
#include <algorithm>

namespace wm {
constexpr UInt32 SearchLimit = 16384;

class PrivateRandom {
public:
    explicit PrivateRandom(UInt32 seed) noexcept {
        const auto key = seed ^ 0x665926cau;
        words_ = {0x075bcd15u * key, 0x159a55e5u * key, 0x1f123bb5u * key, 0x05491333u * key};
    }

    UInt32 next() noexcept {
        const auto mixed = words_[0] ^ (words_[0] << 15);
        const auto tail = words_[3];
        const auto draw = tail ^ mixed ^ ((mixed ^ (tail >> 17)) >> 4);
        words_ = {words_[1], words_[2], tail, draw};
        return draw;
    }

private:
    std::array<UInt32, 4> words_{};
};

class SelectionPlan {
    struct Interval {
        UInt32 end;
        Weapon weapon;
    };

    std::array<UInt32, MaxGrades> gradeEnds_{};
    std::array<std::vector<Interval>, MaxGrades> weaponsByGrade_{};
    UInt32 gradeCount_ = 0, gradeTotal_ = 0;

    bool buildGrade(const WeaponPool& pool, UInt32 grade) {
        auto& intervals = weaponsByGrade_[grade];
        intervals.clear();
        const UInt32 gradeWeight = pool.gradeWeights[grade];
        if (gradeWeight > AnyWeaponField - gradeTotal_) {
            return false;
        }
        gradeTotal_ += gradeWeight;
        gradeEnds_[grade] = gradeTotal_;
        if (!gradeWeight) {
            return true;
        }
        UInt32 cumulative = 0;
        for (const auto& row : pool.rows) {
            const auto weight = row.gradeWeights[grade];
            if (!weight) {
                continue;
            }
            if (weight > AnyWeaponField - cumulative || row.weapon.type >= WeaponTypeCount ||
                row.weapon.id > MaxWeaponId) {
                return false;
            }
            cumulative += weight;
            intervals.push_back({cumulative, row.weapon});
        }
        // Original per-grade stacks: Safi holds 512 entries, Kulve 448.
        return intervals.size() <= (gradeCount_ == 15 ? 512u : 448u);
    }

public:
    bool build(const WeaponPool& pool) {
        if ((pool.gradeCount != 5 && pool.gradeCount != 15) || pool.rows.empty() ||
            pool.rows.size() > MaxWeaponRows) {
            return false;
        }
        gradeCount_ = pool.gradeCount;
        gradeTotal_ = 0;
        for (UInt32 grade = 0; grade < gradeCount_; ++grade) {
            if (!buildGrade(pool, grade)) {
                return false;
            }
        }
        return gradeTotal_ != 0;
    }

    Weapon weaponForDraw(UInt32 dispatchValue) const noexcept {
        if (!gradeTotal_) {
            return {};
        }
        PrivateRandom random(dispatchValue);
        const UInt32 gradeDraw = random.next() % gradeTotal_;
        const auto grade =
            std::upper_bound(gradeEnds_.begin(), gradeEnds_.begin() + gradeCount_, gradeDraw) -
            gradeEnds_.begin();
        if (grade == gradeCount_ || weaponsByGrade_[grade].empty()) {
            return {};
        }
        const auto& candidates = weaponsByGrade_[grade];
        const auto draw = random.next() % candidates.back().end;
        const auto match = std::upper_bound(
            candidates.begin(), candidates.end(), draw,
            [](UInt32 value, const Interval& interval) { return value < interval.end; });
        return match == candidates.end() ? Weapon{} : match->weapon;
    }

    static bool matches(Weapon candidate, Weapon target) noexcept {
        return candidate.type == target.type &&
               (target.id == AnyWeaponField || candidate.id == target.id);
    }

    bool eligible(Weapon target) const noexcept {
        for (UInt32 grade = 0; grade < gradeCount_; ++grade) {
            if (gradeEnds_[grade] == (grade ? gradeEnds_[grade - 1] : 0)) {
                continue;
            }
            for (const auto& option : weaponsByGrade_[grade]) {
                if (matches(option.weapon, target)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool search(UInt32 vanilla, Weapon target, UInt32& replacement, Weapon& outcome,
                UInt32 budget = SearchLimit) const noexcept {
        if (target.type >= WeaponTypeCount || !eligible(target)) {
            return false;
        }
        // Unsigned wrap and the order of probes are part of the 0.4.0 selection contract.
        constexpr UInt32 probeStride = 0x9e3779b9u;
        for (UInt32 probe = 0; probe < budget; ++probe) {
            const UInt32 value = vanilla + probe * probeStride;
            const Weapon candidate = weaponForDraw(value);
            if (matches(candidate, target)) {
                replacement = value;
                outcome = candidate;
                return true;
            }
        }
        return false;
    }
};
} // namespace wm
