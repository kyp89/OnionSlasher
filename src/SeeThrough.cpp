#include "SeeThrough.hpp"

#include <raymath.h>
#include <rlgl.h>

#include <cmath>

namespace seethrough {

Sight LinesTo(const Camera3D& cam, Vector3 feet)
{
    const Vector3 fwd = Vector3Subtract(cam.target, cam.position);
    const Vector3 side = Vector3Scale(Vector3Normalize(Vector3CrossProduct(fwd, cam.up)), 0.35f);
    const Vector3 chest = Vector3Add(feet, {0.0f, 1.2f, 0.0f});
    return {cam.position,
            {Vector3Add(feet, {0.0f, 0.5f, 0.0f}), chest, Vector3Add(feet, {0.0f, 1.8f, 0.0f}),
             Vector3Add(chest, side), Vector3Subtract(chest, side)}};
}

float Step(float opacity, bool hides, float hiddenOpacity, float dt)
{
    const float want = hides ? hiddenOpacity : 1.0f;
    opacity += (want - opacity) * (1.0f - std::exp(-(hides ? 14.0f : 5.0f) * dt));
    return (!hides && opacity > 0.99f) ? 1.0f : opacity;
}

void Draw(const std::function<void()>& drawObject)
{
    rlDrawRenderBatchActive();
    rlColorMask(false, false, false, false);  // najpierw sama głębia...
    drawObject();
    rlColorMask(true, true, true, false);     // ...potem kolor; alfa obrazu zostaje pełna (display::EndWorld)
    drawObject();
    rlColorMask(true, true, true, true);
}

} // namespace seethrough
