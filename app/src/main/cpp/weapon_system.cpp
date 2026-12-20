#include "weapon_system.h"

#include <algorithm>
#include <cmath>

namespace nexus {
namespace {
constexpr int kMagazineCapacity = 30;
constexpr float kFireInterval = 0.16f;
constexpr float kReloadSeconds = 1.45f;
float finiteNonNegative(float value) {
    return std::isfinite(value) ? std::max(0.0f, value) : 0.0f;
}
}
void ResetWeapon(WeaponState& state, int magazine, int reserveAmmo) {
    state = WeaponState{};
    state.magazine = std::clamp(magazine, 0, kMagazineCapacity);
    state.reserveAmmo = std::clamp(reserveAmmo, 0, 999);
}
void TickWeapon(WeaponState& state, float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.25f);
    state.fireCooldown = std::max(0.0f, finiteNonNegative(state.fireCooldown) - dt);
    if (!state.reloading) return;
    state.reloadRemaining = std::max(0.0f, finiteNonNegative(state.reloadRemaining) - dt);
    if (state.reloadRemaining > 0.0f) return;
    const int needed = kMagazineCapacity - std::clamp(state.magazine, 0, kMagazineCapacity);
    const int transfer = std::min(needed, std::clamp(state.reserveAmmo, 0, 999));
    state.magazine += transfer;
    state.reserveAmmo -= transfer;
    state.reloading = false;
}
bool TryFireWeapon(WeaponState& state) {
    if (state.reloading || state.magazine <= 0 || state.fireCooldown > 0.0f) return false;
    --state.magazine;
    state.fireCooldown = kFireInterval;
    return true;
}
bool BeginWeaponReload(WeaponState& state) {
    if (state.reloading || state.magazine >= kMagazineCapacity || state.reserveAmmo <= 0)
        return false;
    state.reloading = true;
    state.reloadRemaining = kReloadSeconds;
    return true;
}
} // namespace nexus
