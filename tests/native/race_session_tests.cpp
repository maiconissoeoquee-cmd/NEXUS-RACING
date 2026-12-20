#include "race_session.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using namespace nexus;
    RaceSession race;
    StartRace(race, 3);
    assert(race.phase == RacePhase::Countdown);
    assert(race.targetLaps == 3);
    assert(std::fabs(race.countdownSeconds - 3.0f) < 0.001f);

    for (int i = 0; i < 30; ++i) UpdateRaceSession(race, 0.1f, false);
    assert(race.phase == RacePhase::Running);
    assert(race.completedLaps == 0);
    assert(race.elapsedSeconds == 0.0f);

    for (int i = 0; i < 100; ++i) UpdateRaceSession(race, 0.1f, false);
    const float firstLapTime = race.lapElapsedSeconds;
    assert(firstLapTime > 9.9f && firstLapTime <= 10.1f);
    UpdateRaceSession(race, 0.1f, true);
    assert(race.completedLaps == 1);
    assert(race.lastLapSeconds > 9.9f);
    assert(std::fabs(race.bestLapSeconds - race.lastLapSeconds) < 0.001f);

    for (int lap = 0; lap < 2; ++lap) {
        const int steps = lap == 0 ? 80 : 70;
        for (int i = 0; i < steps; ++i) UpdateRaceSession(race, 0.1f, false);
        UpdateRaceSession(race, 0.1f, true);
    }
    assert(race.completedLaps == 3);
    assert(race.phase == RacePhase::Finished);
    assert(race.bestLapSeconds > 6.9f && race.bestLapSeconds < firstLapTime);

    const float frozenTime = race.elapsedSeconds;
    UpdateRaceSession(race, 1.0f, false);
    assert(race.elapsedSeconds == frozenTime);

    StartFreeDrive(race);
    assert(race.phase == RacePhase::FreeDrive);
    UpdateRaceSession(race, 0.1f, false);
    UpdateRaceSession(race, 0.1f, true);
    assert(race.phase == RacePhase::FreeDrive);
    assert(race.completedLaps == 1);

    const float beforeInvalid = race.elapsedSeconds;
    UpdateRaceSession(race, std::numeric_limits<float>::quiet_NaN(), true);
    assert(race.elapsedSeconds == beforeInvalid);

    std::cout << "NEXUS race session tests passed\n";
    return 0;
}
