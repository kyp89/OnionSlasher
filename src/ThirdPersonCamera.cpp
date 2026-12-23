#include "ThirdPersonCamera.hpp"

#include <raymath.h>
#include <cmath>

void ThirdPersonCamera::Init(Vector3 targetPos, float initialYaw)
{
    yaw = initialYaw;
    smoothTarget_ = Vector3Add(targetPos, {0.0f, targetHeight, 0.0f});
    cam_.up = {0.0f, 1.0f, 0.0f};
    cam_.fovy = 55.0f;
    cam_.projection = CAMERA_PERSPECTIVE;
    Update(targetPos, {0.0f, 0.0f}, 0.0f, 0.0f);
}

Vector3 ThirdPersonCamera::Forward() const
{
    return {std::sin(yaw), 0.0f, std::cos(yaw)};
}

Vector3 ThirdPersonCamera::Right() const
{
    // cross(forward, up) w układzie prawoskrętnym Y-up
    return {-std::cos(yaw), 0.0f, std::sin(yaw)};
}

void ThirdPersonCamera::Update(Vector3 targetPos, Vector2 lookDelta, float zoom, float dt)
{
    yaw   += lookDelta.x;
    pitch  = Clamp(pitch + lookDelta.y, minPitch, maxPitch);
    distance = Clamp(distance - zoom * 0.6f, minDistance, maxDistance);

    // Wygładzone podążanie za postacią (niezależne od FPS)
    const Vector3 desiredTarget = Vector3Add(targetPos, {0.0f, targetHeight, 0.0f});
    const float t = (dt > 0.0f) ? 1.0f - std::exp(-followSharpness * dt) : 1.0f;
    smoothTarget_ = Vector3Lerp(smoothTarget_, desiredTarget, t);

    const Vector3 fwd = Forward();
    const Vector3 offset = {
        -fwd.x * std::cos(pitch) * distance,
         std::sin(pitch) * distance,
        -fwd.z * std::cos(pitch) * distance
    };
    const Vector3 shoulder = Vector3Scale(Right(), shoulderOffset);

    cam_.target   = Vector3Add(smoothTarget_, shoulder);
    cam_.position = Vector3Add(cam_.target, offset);
    if (cam_.position.y < 0.3f) cam_.position.y = 0.3f;  // nie wchodź pod ziemię
}

void ThirdPersonCamera::PullIn(float clear, float dt)
{
    pull_ = (clear < pull_) ? clear : pull_ + (clear - pull_) * (1.0f - std::exp(-5.0f * dt));
    cam_.position = Vector3Lerp(cam_.target, cam_.position, std::fmax(pull_, 0.04f));
    // tuż przy ścianie kamera unosi się nad głowę, inaczej byłaby w środku postaci
    const float up = (1.0f - pull_) * (1.0f - pull_);
    cam_.position.y += 1.1f * up;
    cam_.target = Vector3Add(cam_.target, Vector3Add(Vector3Scale(Forward(), 1.6f * up), {0.0f, 0.6f * up, 0.0f}));
}
