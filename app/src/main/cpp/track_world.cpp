#include "track_world.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace nexus {
namespace {
constexpr float kPi = 3.14159265358979323846f;
const std::array<TrackDefinition, kTrackCount> kTracks{{
    {5400.0f, 11.2f, 2.8f, 0},
    {5400.0f, 11.2f, 3.4f, 1},
    {5400.0f, 11.2f, 3.0f, 2}
}};

void RouteCoefficients(int trackId, float& a1, float& f1,
                       float& a2, float& f2, float& a3, float& f3) {
    switch (trackId) {
        case 1:
            a1 = 5.1f; f1 = 1.0f / 600.0f;
            a2 = 1.0f; f2 = 1.0f / 200.0f;
            a3 = 0.0f; f3 = 0.0f;
            break;
        case 2:
            a1 = 6.0f; f1 = 1.0f / 450.0f;
            a2 = 2.2f; f2 = 1.0f / 150.0f;
            a3 = 0.8f; f3 = 1.0f / 900.0f;
            break;
        default:
            a1 = 3.4f; f1 = 1.0f / 360.0f;
            a2 = 1.1f; f2 = 1.0f / 120.0f;
            a3 = 0.0f; f3 = 0.0f;
            break;
    }
}
} // namespace

const TrackDefinition& GetTrackDefinition(int trackId) {
    const int safeId = std::clamp(trackId, 0, kTrackCount - 1);
    return kTracks[static_cast<std::size_t>(safeId)];
}

TrackSample SampleTrack(int trackId, float progressMeters) {
    const int safeId = std::clamp(trackId, 0, kTrackCount - 1);
    const float progress = std::clamp(std::isfinite(progressMeters) ? progressMeters : 0.0f,
                                      0.0f, kTracks[static_cast<std::size_t>(safeId)].lengthMeters);
    float a1 = 0.0f, f1 = 0.0f, a2 = 0.0f, f2 = 0.0f, a3 = 0.0f, f3 = 0.0f;
    RouteCoefficients(safeId, a1, f1, a2, f2, a3, f3);

    const float w1 = 2.0f * kPi * f1;
    const float w2 = 2.0f * kPi * f2;
    const float w3 = 2.0f * kPi * f3;
    const float center =
        a1 * std::sin(w1 * progress) +
        a2 * std::sin(w2 * progress + (safeId == 2 ? 0.35f : 0.0f)) +
        a3 * std::sin(w3 * progress + 0.6f);
    const float firstDerivative =
        a1 * w1 * std::cos(w1 * progress) +
        a2 * w2 * std::cos(w2 * progress + (safeId == 2 ? 0.35f : 0.0f)) +
        a3 * w3 * std::cos(w3 * progress + 0.6f);
    const float secondDerivative =
        -a1 * w1 * w1 * std::sin(w1 * progress) -
        a2 * w2 * w2 * std::sin(w2 * progress + (safeId == 2 ? 0.35f : 0.0f)) -
        a3 * w3 * w3 * std::sin(w3 * progress + 0.6f);
    const float metric = 1.0f + firstDerivative * firstDerivative;
    const float curvature = secondDerivative / std::pow(metric, 1.5f);
    return {progress, center, firstDerivative, curvature};
}

float TrackProgressFromZ(float worldZ) {
    if (!std::isfinite(worldZ)) return 0.0f;
    return std::clamp(-worldZ, 0.0f, kTrackLengthMeters);
}

float TrackLateralOffset(int trackId, float worldX, float worldZ) {
    const TrackSample sample = SampleTrack(trackId, TrackProgressFromZ(worldZ));
    const float slope = sample.centerSlopePerProgress;
    const float normalScale = 1.0f / std::sqrt(1.0f + slope * slope);
    return (worldX - sample.centerX) * normalScale;
}

} // namespace nexus

bool ResolveCityBuildingCollision(float& worldX, float& worldZ) {
    if (!std::isfinite(worldX) || !std::isfinite(worldZ)) return false;
    const float progress = TrackProgressFromZ(worldZ);
    const int nearest = static_cast<int>(std::lround((progress - 18.0f) / 42.0f));
    for (int index = std::max(0, nearest - 1); index <= nearest + 1; ++index) {
        const float buildingProgress = 18.0f + static_cast<float>(index) * 42.0f;
        if (buildingProgress > kTrackLengthMeters ||
            std::fabs(progress - buildingProgress) > 8.2f) continue;
        const float buildingOffset = 26.2f + static_cast<float>((index * 7) % 5) * 4.0f;
        const float currentLateral = TrackLateralOffset(0, worldX, worldZ);
        for (float side : {-1.0f, 1.0f}) {
            const float centerLateral = side * buildingOffset;
            if (std::fabs(currentLateral - centerLateral) > 5.6f) continue;
            const TrackSample sample = SampleTrack(0, progress);
            const float normalScale = 1.0f / std::sqrt(
                1.0f + sample.centerSlopePerProgress * sample.centerSlopePerProgress);
            worldX = sample.centerX + (centerLateral + side * 5.9f) / normalScale;
            return true;
        }
    }
    return false;
}

} // namespace nexus
