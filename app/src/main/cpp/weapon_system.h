#pragma once

namespace nexus {

struct WeaponState {
    int magazine = 30;
    int reserveAmmo = 120;
    float fireCooldown = 0.0f;
    float reloadRemaining = 0.0f;
    bool reloading = false;
};

// ---- API original (perfil padrao: carregador 30, 0.16 s entre tiros, recarga 1.45 s) ----
void ResetWeapon(WeaponState& state, int magazine = 30, int reserveAmmo = 120);
void TickWeapon(WeaponState& state, float dt);
bool TryFireWeapon(WeaponState& state);
bool BeginWeaponReload(WeaponState& state);

// ---- Catalogo de armas (modelos GLB do arsenal) ----
enum WeaponType : int { kWeaponBren = 0, kWeaponGewehr43 = 1, kWeaponMp40 = 2, kWeaponTypeCount = 3 };
constexpr int kMaxWeaponUpgradeLevel = 5;

struct WeaponProfile {
    int magazineCapacity = 30;
    float fireInterval = 0.16f;
    float reloadSeconds = 1.45f;
    int damage = 34;
    float range = 65.0f;
    float recoil = 0.5f;      // 0..1, intensidade do coice na animacao
    bool automatic = true;    // false = semi-automatica (um toque, um tiro)
};

struct WeaponUpgradeLevels { int damage = 0; int magazine = 0; int reload = 0; };

const char* WeaponName(int type);
int WeaponStartingReserve(int type);
WeaponProfile MakeWeaponProfile(int type, const WeaponUpgradeLevels& levels);

void ResetWeaponWithProfile(WeaponState& state, const WeaponProfile& profile, int reserveAmmo);
void TickWeaponEx(WeaponState& state, const WeaponProfile& profile, float dt);
bool TryFireWeaponEx(WeaponState& state, const WeaponProfile& profile);
bool BeginWeaponReloadEx(WeaponState& state, const WeaponProfile& profile);

} // namespace nexus
