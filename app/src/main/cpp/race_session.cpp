#include "race_session.h"

#include <algorithm>
#include <cmath>

namespace nexus {

void StartRace(RaceSession& session, int targetLaps) {
    session = RaceSession{};
    session.phase = RacePhase::Countdown;
    session.countdownSeconds = 3.0f;
    session.targetLaps = std::clamp(targetLaps, 1, 20);
}

void StartFreeDrive(RaceSession& session) {
    session = RaceSession{};
    session.phase = RacePhase::FreeDrive;
    session.targetLaps = 0;
}

void UpdateRaceSession(RaceSession& session, float dt, bool lapCompleted) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0f, 0.10f);

    if (session.phase == RacePhase::Countdown) {
        session.countdownSeconds = std::max(0.0f, session.countdownSeconds - dt);
        if (session.countdownSeconds <= 0.0001f) {
            session.countdownSeconds = 0.0f;
            session.phase = RacePhase::Running;
        }
        return;
    }

    if (session.phase != RacePhase::Running &&
        session.phase != RacePhase::FreeDrive) {
        return;
    }

    session.elapsedSeconds += dt;
    session.lapElapsedSeconds += dt;
    if (!lapCompleted) return;

    session.lastLapSeconds = session.lapElapsedSeconds;
    if (session.bestLapSeconds <= 0.0f ||
        session.lastLapSeconds < session.bestLapSeconds) {
        session.bestLapSeconds = session.lastLapSeconds;
    }
    session.lapElapsedSeconds = 0.0f;
    ++session.completedLaps;

    if (session.phase == RacePhase::Running &&
        session.completedLaps >= session.targetLaps) {
        session.phase = RacePhase::Finished;
    }
}

} // namespace nexus
