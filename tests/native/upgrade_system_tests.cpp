#include "upgrade_system.h"
#include "vehicle_physics.h"

#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>

int main() {
    using namespace nexus;
    UpgradeState s;
    assert(UpgradeCost(kUpgradeCarEngine, 0) == 400);
    assert(UpgradeCost(kUpgradeCarEngine, 1) == 800);
    assert(UpgradeCost(kUpgradeCarEngine, kMaxUpgradeLevel) == -1);
    assert(UpgradeCost(-1, 0) == -1 && UpgradeCost(kUpgradeKindCount, 0) == -1);
    assert(!BuyUpgrade(s, kUpgradeCarEngine));
    AddCredits(s, 1000);
    assert(BuyUpgrade(s, kUpgradeCarEngine));
    assert(s.credits == 600 && UpgradeLevel(s, kUpgradeCarEngine) == 1);
    assert(!BuyUpgrade(s, kUpgradeCarEngine));
    AddCredits(s, -50); AddCredits(s, 0);
    assert(s.credits == 600);

    UpgradeState rich; AddCredits(rich, kMaxCredits); AddCredits(rich, 1000);
    assert(rich.credits == kMaxCredits);
    for (int i = 0; i < 20; ++i) BuyUpgrade(rich, kUpgradeSoldierHealth);
    assert(UpgradeLevel(rich, kUpgradeSoldierHealth) == kMaxUpgradeLevel);
    assert(SoldierMaxHealth(rich) == 200.0f && SoldierMaxHealth(UpgradeState{}) == 100.0f);

    UpgradeState car; car.levels[kUpgradeCarEngine] = 5; car.levels[kUpgradeCarGrip] = 5; car.levels[kUpgradeCarBrakes] = 5;
    const CarUpgradeScale cs = CarScaleFor(car);
    assert(cs.acceleration > 1.3f && cs.maxSpeed > 1.15f && cs.grip > 1.1f && cs.brake > 1.2f);

    char buf[96];
    const int n = SerializeUpgrades(car, buf, sizeof(buf));
    assert(n > 0 && std::strncmp(buf, "NXU1;0;5;5;5;0;0;0;0", 20) == 0);
    UpgradeState back; back.credits = 7;
    assert(DeserializeUpgrades(buf, &back) && back.levels[kUpgradeCarEngine] == 5 && back.credits == 0);
    UpgradeState keep; keep.credits = 42;
    assert(!DeserializeUpgrades("lixo", &keep) && keep.credits == 42);
    assert(!DeserializeUpgrades("NXU1;10;9;0;0;0;0;0;0", &keep));
    assert(!DeserializeUpgrades("NXU1;10;1;1;1", &keep));
    assert(!DeserializeUpgrades("NXU1;10;1;1;1;1;1;1;1;99", &keep));
    assert(!DeserializeUpgrades(nullptr, &keep));
    assert(SerializeUpgrades(car, buf, 4) == -1);

    const VehicleTuning base = TuningForVehicle(0);
    SetVehicleUpgradeScale({cs.acceleration, cs.maxSpeed, cs.grip, cs.brake});
    const VehicleTuning up = TuningForVehicle(0);
    assert(up.accelerationMps2 > base.accelerationMps2 && up.maxSpeedMps > base.maxSpeedMps);
    assert(up.tireGrip > base.tireGrip && up.brakeDecelerationMps2 > base.brakeDecelerationMps2);
    assert(MaxSpeedForVehicle(0) == up.maxSpeedMps);
    SetVehicleUpgradeScale({});
    assert(std::fabs(TuningForVehicle(0).maxSpeedMps - base.maxSpeedMps) < 1e-4f);
    SetVehicleUpgradeScale({100.0f, -3.0f, NAN, 0.0f});
    const VehicleTuning wild = TuningForVehicle(0);
    assert(wild.accelerationMps2 <= base.accelerationMps2 * 2.001f && wild.maxSpeedMps >= base.maxSpeedMps * 0.499f);
    SetVehicleUpgradeScale({});
    std::cout << "Upgrade system tests passed\n";
    return 0;
}
