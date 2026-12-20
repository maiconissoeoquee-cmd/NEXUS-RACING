#pragma once

namespace nexus {

struct WeaponState {
    int magazine = 30;
    int reserveAmmo = 120;
    float fireCooldown = 0.0f;
    float reloadRemaining = 0.0f;
    bool reloading = false;
};

void ResetWeapon(WeaponState& state, int magazine = 30, int reserveAmmo = 120);
void TickWeapon(WeaponState& state, float dt);
bool TryFireWeapon(WeaponState& state);
bool BeginWeaponReload(WeaponState& state);

} // namespace nexus
