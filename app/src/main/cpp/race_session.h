#pragma once

namespace nexus {

enum class RacePhase : int {
    Ready = 0,
    Countdown = 1,
    Running = 2,
    Finished = 3,
    FreeDrive = 4
};

struct RaceSession {
    RacePhase phase = RacePhase::Ready;
    float countdownSeconds = 0.0f;
    float elapsedSeconds = 0.0f;
    float lapElapsedSeconds = 0.0f;
    float lastLapSeconds = 0.0f;
    float bestLapSeconds = 0.0f;
    int completedLaps = 0;
    int targetLaps = 3;
};

void StartRace(RaceSession& session, int targetLaps = 3);
void StartFreeDrive(RaceSession& session);
void UpdateRaceSession(RaceSession& session, float dt, bool lapCompleted);

} // namespace nexus
