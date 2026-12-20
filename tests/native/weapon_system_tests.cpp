#include "weapon_system.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    nexus::WeaponState state;
    nexus::ResetWeapon(state);
    assert(state.magazine == 30 && state.reserveAmmo == 120);

    assert(nexus::TryFireWeapon(state));
    assert(state.magazine == 29);
    assert(!nexus::TryFireWeapon(state)); // Fire-rate gate.
    nexus::TickWeapon(state, 0.16f);
    assert(nexus::TryFireWeapon(state));
    assert(state.magazine == 28);

    assert(nexus::BeginWeaponReload(state));
    assert(!nexus::TryFireWeapon(state));
    assert(!nexus::BeginWeaponReload(state));
    for (int i = 0; i < 4; ++i) nexus::TickWeapon(state, 0.25f);
    assert(state.reloading && state.magazine == 28);
    for (int i = 0; i < 2; ++i) nexus::TickWeapon(state, 0.25f);
    assert(!state.reloading && state.magazine == 30 && state.reserveAmmo == 118);

    nexus::ResetWeapon(state, 0, 5);
    assert(!nexus::TryFireWeapon(state));
    assert(nexus::BeginWeaponReload(state));
    for (int i = 0; i < 6; ++i) nexus::TickWeapon(state, 0.25f);
    assert(state.magazine == 5 && state.reserveAmmo == 0);
    assert(!nexus::BeginWeaponReload(state));

    const int before = state.magazine;
    nexus::TickWeapon(state, std::numeric_limits<float>::quiet_NaN());
    assert(state.magazine == before);
    assert(std::isfinite(state.fireCooldown));

    std::cout << "Weapon system tests passed\n";
    return 0;
}
