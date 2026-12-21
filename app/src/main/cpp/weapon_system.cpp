#include "weapon_system.h"

#include <algorithm>
#include <cmath>

namespace nexus {
namespace {
float finiteNonNegative(float value) {
    return std::isfinite(value) ? std::max(0.0f, value) : 0.0f;
}
int clampLevel(int level) { return std::clamp(level, 0, kMaxWeaponUpgradeLevel); }
}  // namespace

const char* WeaponName(int type) {
    switch (type) {
        case kWeaponBren: return "BREN MK II";
        case kWeaponGewehr43: return "GEWEHR 43";
        case kWeaponMp40: return "MP40";
        default: return "ARMA";
    }
}

int WeaponStartingReserve(int type) {
    switch (type) {
        case kWeaponBren: return 150;
        case kWeaponGewehr43: return 60;
        case kWeaponMp40: return 160;
        default: return 120;
    }
}

WeaponProfile MakeWeaponProfile(int type, const WeaponUpgradeLevels& levels) {
    WeaponProfile p;
    switch (type) {
        case kWeaponBren:
            p = {30, 0.11f, 2.10f, 30, 90.0f, 0.60f, true}; break;
        case kWeaponGewehr43:
            p = {10, 0.42f, 1.80f, 70, 130.0f, 1.00f, false}; break;
        case kWeaponMp40:
            p = {32, 0.085f, 1.60f, 18, 55.0f, 0.35f, true}; break;
        default: break;
    }
    const int dmg = clampLevel(levels.damage);
    const int mag = clampLevel(levels.magazine);
    const int rel = clampLevel(levels.reload);
    p.damage = static_cast<int>(std::lround(p.damage * (1.0f + 0.12f * dmg)));
    p.magazineCapacity = static_cast<int>(std::lround(p.magazineCapacity * (1.0f + 0.15f * mag)));
    p.reloadSeconds = std::max(0.55f, p.reloadSeconds * (1.0f - 0.08f * rel));
    return p;
}

void ResetWeaponWithProfile(WeaponState& state, const WeaponProfile& profile, int reserveAmmo) {
    state = WeaponState{};
    state.magazine = std::max(1, profile.magazineCapacity);
    state.reserveAmmo = std::clamp(reserveAmmo, 0, 999);
}

void TickWeaponEx(WeaponState& state, const WeaponProfile& profile, float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.25f);
    state.fireCooldown = std::max(0.0f, finiteNonNegative(state.fireCooldown) - dt);
    if (!state.reloading) return;
    state.reloadRemaining = std::max(0.0f, finiteNonNegative(state.reloadRemaining) - dt);
    if (state.reloadRemaining > 0.0f) return;
    const int capacity = std::max(1, profile.magazineCapacity);
    const int needed = capacity - std::clamp(state.magazine, 0, capacity);
    const int transfer = std::min(needed, std::clamp(state.reserveAmmo, 0, 999));
    state.magazine += transfer;
    state.reserveAmmo -= transfer;
    state.reloading = false;
}

bool TryFireWeaponEx(WeaponState& state, const WeaponProfile& profile) {
    if (state.reloading || state.magazine <= 0 || state.fireCooldown > 0.0f) return false;
    --state.magazine;
    state.fireCooldown = std::max(0.02f, profile.fireInterval);
    return true;
}

bool BeginWeaponReloadEx(WeaponState& state, const WeaponProfile& profile) {
    if (state.reloading || state.magazine >= std::max(1, profile.magazineCapacity) ||
        state.reserveAmmo <= 0)
        return false;
    state.reloading = true;
    state.reloadRemaining = std::max(0.1f, profile.reloadSeconds);
    return true;
}

void ResetWeapon(WeaponState& state, int magazine, int reserveAmmo) {
    state = WeaponState{};
    state.magazine = std::clamp(magazine, 0, 30);
    state.reserveAmmo = std::clamp(reserveAmmo, 0, 999);
}
void TickWeapon(WeaponState& state, float dt) { TickWeaponEx(state, WeaponProfile{}, dt); }
bool TryFireWeapon(WeaponState& state) { return TryFireWeaponEx(state, WeaponProfile{}); }
bool BeginWeaponReload(WeaponState& state) { return BeginWeaponReloadEx(state, WeaponProfile{}); }

} // namespace nexus
