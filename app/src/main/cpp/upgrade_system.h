#pragma once

namespace nexus {

enum UpgradeKind : int {
    kUpgradeCarEngine = 0,
    kUpgradeCarGrip,
    kUpgradeCarBrakes,
    kUpgradeWeaponDamage,
    kUpgradeWeaponMagazine,
    kUpgradeWeaponReload,
    kUpgradeSoldierHealth,
    kUpgradeKindCount
};
constexpr int kMaxUpgradeLevel = 5;
constexpr int kMaxCredits = 9999999;

struct UpgradeState {
    int credits = 0;
    int levels[kUpgradeKindCount] = {0, 0, 0, 0, 0, 0, 0};
};

struct CarUpgradeScale { float acceleration = 1.0f; float maxSpeed = 1.0f; float grip = 1.0f; float brake = 1.0f; };

const char* UpgradeName(int kind);
int UpgradeLevel(const UpgradeState& state, int kind);
int UpgradeCost(int kind, int currentLevel);   // custo para subir de currentLevel para +1; -1 se maximo/invalido
bool CanBuyUpgrade(const UpgradeState& state, int kind);
bool BuyUpgrade(UpgradeState& state, int kind);
void AddCredits(UpgradeState& state, int amount);

CarUpgradeScale CarScaleFor(const UpgradeState& state);
float SoldierMaxHealth(const UpgradeState& state);

// Formato texto "NXU1;credits;l0;l1;...;l6" para salvar em SharedPreferences.
int SerializeUpgrades(const UpgradeState& state, char* out, int capacity);   // retorna tamanho ou -1
bool DeserializeUpgrades(const char* text, UpgradeState* out);               // false se invalido (out intacto)

} // namespace nexus
