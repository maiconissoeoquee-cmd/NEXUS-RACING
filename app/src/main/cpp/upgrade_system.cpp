#include "upgrade_system.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace nexus {
namespace {
bool validKind(int kind) { return kind >= 0 && kind < kUpgradeKindCount; }
int baseCost(int kind) {
    switch (kind) {
        case kUpgradeCarEngine: return 400;
        case kUpgradeCarGrip: return 300;
        case kUpgradeCarBrakes: return 250;
        case kUpgradeWeaponDamage: return 350;
        case kUpgradeWeaponMagazine: return 250;
        case kUpgradeWeaponReload: return 250;
        case kUpgradeSoldierHealth: return 300;
        default: return 0;
    }
}
}  // namespace

const char* UpgradeName(int kind) {
    switch (kind) {
        case kUpgradeCarEngine: return "MOTOR";
        case kUpgradeCarGrip: return "PNEUS";
        case kUpgradeCarBrakes: return "FREIOS";
        case kUpgradeWeaponDamage: return "DANO";
        case kUpgradeWeaponMagazine: return "PENTE";
        case kUpgradeWeaponReload: return "RECARGA";
        case kUpgradeSoldierHealth: return "VIDA";
        default: return "?";
    }
}

int UpgradeLevel(const UpgradeState& state, int kind) {
    return validKind(kind) ? std::clamp(state.levels[kind], 0, kMaxUpgradeLevel) : 0;
}

int UpgradeCost(int kind, int currentLevel) {
    if (!validKind(kind) || currentLevel < 0 || currentLevel >= kMaxUpgradeLevel) return -1;
    return baseCost(kind) * (currentLevel + 1);
}

bool CanBuyUpgrade(const UpgradeState& state, int kind) {
    const int cost = UpgradeCost(kind, UpgradeLevel(state, kind));
    return cost > 0 && state.credits >= cost;
}

bool BuyUpgrade(UpgradeState& state, int kind) {
    if (!CanBuyUpgrade(state, kind)) return false;
    state.credits -= UpgradeCost(kind, UpgradeLevel(state, kind));
    state.levels[kind] = UpgradeLevel(state, kind) + 1;
    return true;
}

void AddCredits(UpgradeState& state, int amount) {
    if (amount <= 0) return;
    const long long sum = static_cast<long long>(std::max(0, state.credits)) + amount;
    state.credits = static_cast<int>(std::min<long long>(sum, kMaxCredits));
}

CarUpgradeScale CarScaleFor(const UpgradeState& state) {
    CarUpgradeScale s;
    const int engine = UpgradeLevel(state, kUpgradeCarEngine);
    s.acceleration = 1.0f + 0.07f * engine;
    s.maxSpeed = 1.0f + 0.035f * engine;
    s.grip = 1.0f + 0.04f * UpgradeLevel(state, kUpgradeCarGrip);
    s.brake = 1.0f + 0.06f * UpgradeLevel(state, kUpgradeCarBrakes);
    return s;
}

float SoldierMaxHealth(const UpgradeState& state) {
    return 100.0f + 20.0f * UpgradeLevel(state, kUpgradeSoldierHealth);
}

int SerializeUpgrades(const UpgradeState& state, char* out, int capacity) {
    if (!out || capacity < 8) return -1;
    int n = std::snprintf(out, static_cast<std::size_t>(capacity), "NXU1;%d", std::clamp(state.credits, 0, kMaxCredits));
    if (n < 0 || n >= capacity) return -1;
    for (int i = 0; i < kUpgradeKindCount; ++i) {
        const int m = std::snprintf(out + n, static_cast<std::size_t>(capacity - n), ";%d", UpgradeLevel(state, i));
        if (m < 0 || n + m >= capacity) return -1;
        n += m;
    }
    return n;
}

bool DeserializeUpgrades(const char* text, UpgradeState* out) {
    if (!text || !out || std::strncmp(text, "NXU1;", 5) != 0) return false;
    UpgradeState parsed;
    const char* p = text + 5;
    char* end = nullptr;
    long credits = std::strtol(p, &end, 10);
    if (end == p || credits < 0 || credits > kMaxCredits) return false;
    parsed.credits = static_cast<int>(credits);
    p = end;
    for (int i = 0; i < kUpgradeKindCount; ++i) {
        if (*p != ';') return false;
        ++p;
        const long level = std::strtol(p, &end, 10);
        if (end == p || level < 0 || level > kMaxUpgradeLevel) return false;
        parsed.levels[i] = static_cast<int>(level);
        p = end;
    }
    if (*p != '\0') return false;
    *out = parsed;
    return true;
}

} // namespace nexus
