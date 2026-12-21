#include "weapon_system.h"

#include <cassert>
#include <iostream>

int main() {
    using namespace nexus;
    const WeaponUpgradeLevels none;
    const WeaponProfile bren = MakeWeaponProfile(kWeaponBren, none);
    const WeaponProfile g43 = MakeWeaponProfile(kWeaponGewehr43, none);
    const WeaponProfile mp40 = MakeWeaponProfile(kWeaponMp40, none);
    assert(bren.magazineCapacity == 30 && bren.automatic);
    assert(g43.magazineCapacity == 10 && !g43.automatic && g43.damage > bren.damage);
    assert(mp40.fireInterval < bren.fireInterval && mp40.damage < bren.damage);

    WeaponUpgradeLevels maxed{99, 99, 99};
    const WeaponProfile bren5 = MakeWeaponProfile(kWeaponBren, maxed);
    assert(bren5.damage > bren.damage);
    assert(bren5.magazineCapacity > bren.magazineCapacity);
    assert(bren5.reloadSeconds < bren.reloadSeconds && bren5.reloadSeconds >= 0.55f);
    WeaponUpgradeLevels lvl5{kMaxWeaponUpgradeLevel, kMaxWeaponUpgradeLevel, kMaxWeaponUpgradeLevel};
    assert(MakeWeaponProfile(kWeaponBren, lvl5).damage == bren5.damage);

    WeaponState state;
    ResetWeaponWithProfile(state, g43, WeaponStartingReserve(kWeaponGewehr43));
    assert(state.magazine == 10 && state.reserveAmmo == 60);
    assert(TryFireWeaponEx(state, g43));
    assert(!TryFireWeaponEx(state, g43));
    TickWeaponEx(state, g43, 0.25f);
    assert(!TryFireWeaponEx(state, g43));
    TickWeaponEx(state, g43, 0.25f);
    assert(TryFireWeaponEx(state, g43));
    assert(state.magazine == 8);

    assert(BeginWeaponReloadEx(state, g43));
    for (int i = 0; i < 10; ++i) TickWeaponEx(state, g43, 0.25f);
    assert(!state.reloading && state.magazine == 10 && state.reserveAmmo == 58);

    const WeaponProfile g43up = MakeWeaponProfile(kWeaponGewehr43, WeaponUpgradeLevels{0, 4, 0});
    assert(g43up.magazineCapacity > 10);
    ResetWeaponWithProfile(state, g43up, 100);
    state.magazine = 0;
    assert(BeginWeaponReloadEx(state, g43up));
    for (int i = 0; i < 12; ++i) TickWeaponEx(state, g43up, 0.25f);
    assert(state.magazine == g43up.magazineCapacity);
    assert(WeaponName(kWeaponMp40)[0] != '\0');
    std::cout << "Weapon catalog tests passed\n";
    return 0;
}
