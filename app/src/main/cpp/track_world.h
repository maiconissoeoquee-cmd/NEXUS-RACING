#pragma once

namespace nexus {

constexpr int kTrackCount = 3;
constexpr float kTrackLengthMeters = 5400.0f;
constexpr float kWorldChunkLengthMeters = 180.0f;
constexpr float kTrackRoadHalfWidthMeters = 11.2f;

struct TrackDefinition {
    float lengthMeters = kTrackLengthMeters;
    float roadHalfWidthMeters = kTrackRoadHalfWidthMeters;
    float shoulderWidthMeters = 2.8f;
    int theme = 0; // 0 neon city, 1 tropical coast, 2 mountain pass
};

struct TrackSample {
    float progressMeters = 0.0f;
    float centerX = 0.0f;
    float centerSlopePerProgress = 0.0f;
    float curvaturePerMeter = 0.0f;
};

const TrackDefinition& GetTrackDefinition(int trackId);
TrackSample SampleTrack(int trackId, float progressMeters);
float TrackProgressFromZ(float worldZ);
float TrackLateralOffset(int trackId, float worldX, float worldZ);
bool ResolveCityBuildingCollision(float& worldX, float& worldZ);

} // namespace nexus
