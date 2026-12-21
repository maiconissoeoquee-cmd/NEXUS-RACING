#include "track_world.h"
#include "vehicle_physics.h"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    using namespace nexus;

    assert(GetTrackDefinition(-1).theme == 0);
    assert(GetTrackDefinition(0).lengthMeters == kTrackLengthMeters);
    assert(GetTrackDefinition(1).theme == 1);
    assert(GetTrackDefinition(2).theme == 2);

    // Track routes are deterministic, distinct, finite and stay inside the road envelope.
    for (int trackId = 0; trackId < kTrackCount; ++trackId) {
        float previousCenter = SampleTrack(trackId, 0.0f).centerX;
        for (int step = 1; step <= 540; ++step) {
            const float progress = static_cast<float>(step) * 10.0f;
            const TrackSample sample = SampleTrack(trackId, progress);
            assert(std::isfinite(sample.centerX));
            assert(std::isfinite(sample.centerSlopePerProgress));
            assert(std::isfinite(sample.curvaturePerMeter));
            assert(std::fabs(sample.centerX) < 10.0f);
            assert(std::fabs(sample.centerX - previousCenter) < 2.0f);
            previousCenter = sample.centerX;
        }
    }
    bool cityDiffersFromCoast = false;
    bool coastDiffersFromMountain = false;
    for (int step = 1; step < 540; ++step) {
        const float progress = static_cast<float>(step) * 10.0f;
        cityDiffersFromCoast |= std::fabs(SampleTrack(0, progress).centerX -
                                          SampleTrack(1, progress).centerX) > 0.75f;
        coastDiffersFromMountain |= std::fabs(SampleTrack(1, progress).centerX -
                                              SampleTrack(2, progress).centerX) > 0.75f;
    }
    assert(cityDiffersFromCoast);
    assert(coastDiffersFromMountain);
    // Every route closes at the start/finish with matching center and tangent.
    for (int trackId = 0; trackId < kTrackCount; ++trackId) {
        const TrackSample start = SampleTrack(trackId, 0.0f);
        const TrackSample finish = SampleTrack(trackId, kTrackLengthMeters);
        assert(std::fabs(start.centerX - finish.centerX) < 0.0001f);
        assert(std::fabs(start.centerSlopePerProgress -
                         finish.centerSlopePerProgress) < 0.0001f);
    }

    assert(TrackProgressFromZ(10.0f) == 0.0f);
    assert(TrackProgressFromZ(-125.0f) == 125.0f);
    assert(TrackProgressFromZ(-99999.0f) == 99999.0f);
    assert(TrackProgressFromZ(-99999.0f) > kTrackLengthMeters);
    assert(TrackProgressFromZ(std::nanf("")) == 0.0f);

    const TrackSample curve = SampleTrack(2, 420.0f);
    const float offset = TrackLateralOffset(2, curve.centerX + 4.0f, -420.0f);
    assert(std::fabs(offset) > 3.0f && std::fabs(offset) < 4.1f);

    // The road-edge response follows the selected curved centerline, not a global X wall.
    TrackBounds curvedBounds;
    curvedBounds.followTrackCenterline = true;
    curvedBounds.trackId = 2;
    curvedBounds.roadHalfWidthMeters = GetTrackDefinition(2).roadHalfWidthMeters;
    VehicleState state;
    const float progress = 420.0f;
    const TrackSample sample = SampleTrack(2, progress);
    const float normalLength = std::sqrt(1.0f +
                                         sample.centerSlopePerProgress *
                                         sample.centerSlopePerProgress);
    state.z = -progress;
    state.x = sample.centerX + (curvedBounds.roadHalfWidthMeters + 2.0f) * normalLength;
    state.yaw = 0.0f;
    state.speed = 18.0f;
    StepVehicle(state, DriveInput{}, 0, 0.016f, curvedBounds);
    assert(state.collided);
    assert(state.collisionImpulse > 0.0f);
    assert(std::fabs(TrackLateralOffset(2, state.x, state.z)) <=
           curvedBounds.roadHalfWidthMeters - 1.0f);

    // Road-edge projection and collision use the same route math for every region.
    for (int trackId = 0; trackId < kTrackCount; ++trackId) {
        TrackBounds bounds;
        bounds.followTrackCenterline = true;
        bounds.trackId = trackId;
        bounds.roadHalfWidthMeters = GetTrackDefinition(trackId).roadHalfWidthMeters;
        const float p = 970.0f;
        const TrackSample route = SampleTrack(trackId, p);
        const float routeNormal = std::sqrt(1.0f +
            route.centerSlopePerProgress * route.centerSlopePerProgress);
        VehicleState edgeCar;
        edgeCar.z = -p;
        edgeCar.x = route.centerX + (bounds.roadHalfWidthMeters + 1.5f) * routeNormal;
        edgeCar.speed = 12.0f;
        StepVehicle(edgeCar, DriveInput{}, trackId, 0.016f, bounds);
        assert(edgeCar.collided);
        assert(std::fabs(TrackLateralOffset(trackId, edgeCar.x, edgeCar.z)) <
               bounds.roadHalfWidthMeters);
    }

    // City building footprints are solid, but the main road remains clear.
    const TrackSample city = SampleTrack(0, 18.0f);
    const float cityNormal = std::sqrt(1.0f +
        city.centerSlopePerProgress * city.centerSlopePerProgress);
    float buildingX = city.centerX + 26.2f * cityNormal;
    float buildingZ = -18.0f;
    assert(ResolveCityBuildingCollision(buildingX, buildingZ));
    const float sidewalkOffset = TrackLateralOffset(0, buildingX, buildingZ);
    assert(sidewalkOffset > 31.0f && sidewalkOffset < 34.0f);

    float clearRoadX = city.centerX;
    float clearRoadZ = -18.0f;
    assert(!ResolveCityBuildingCollision(clearRoadX, clearRoadZ));

    // The city facade collision grid continues far beyond the original 5.4 km lap.
    constexpr float distantBuildingProgress = 18.0f + 2380.0f * 42.0f;
    const TrackSample distantCity = SampleTrack(0, distantBuildingProgress);
    const float distantOffset = 26.2f + static_cast<float>((2380 * 7) % 5) * 4.0f;
    const float distantNormal = std::sqrt(1.0f +
        distantCity.centerSlopePerProgress * distantCity.centerSlopePerProgress);
    float distantBuildingX = distantCity.centerX + distantOffset * distantNormal;
    float distantBuildingZ = -distantBuildingProgress;
    assert(ResolveCityBuildingCollision(distantBuildingX, distantBuildingZ));

    // A car entering a building footprint loses speed and records a collision.
    TrackBounds cityBounds;
    cityBounds.minX = -96.0f; cityBounds.maxX = 96.0f;
    cityBounds.minZ = -10000000.0f; cityBounds.maxZ = 0.0f;
    cityBounds.cityBuildingCollision = true;
    VehicleState cityCar;
    cityCar.x = city.centerX + 26.2f * cityNormal;
    cityCar.z = -18.0f; cityCar.speed = 16.0f;
    StepVehicle(cityCar, DriveInput{}, 0, 0.016f, cityBounds);
    assert(cityCar.collided && cityCar.speed < 8.0f);

    std::cout << "NEXUS track world tests passed\n";
    return 0;
}
