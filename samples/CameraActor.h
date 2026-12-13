#pragma once

#include "VecMath.h"

#include <numbers>

class InputMapper;
class CameraNode;

class CameraActor
{
public:
    static constexpr float kDefaultRotPerMouseMove = 0.0001f * 2 * std::numbers::pi_v<float>;
    static constexpr float kMouseWheelScale = 20.0f;
    static constexpr float kDefaultMovePerSec = 5.0f;

    CameraActor() = delete;

    explicit CameraActor(InputMapper& inputMapper, CameraNode& cameraNode);

    void Update(const InputMapper& inputMapper, const float deltaSeconds);

    void SetTranslation(const glm::vec3& location);

    void SetRotation(const UnitQuatf& rotation);

private:
    static constexpr float kHalfPi = std::numbers::pi_v<float> * 0.5f;

    static UnitQuatf ClampRot(const float delta, const glm::vec3& axis)
    {
        float rot = std::max(delta, -kHalfPi);
        rot = std::min(rot, kHalfPi);
        return UnitQuatf(Radiansf(rot), axis);
    }

    CameraNode* m_CameraNode{ nullptr };

    glm::vec3 m_TargetTranslation{ 0, 0, 0 };
    UnitQuatf m_TargetRotation = UnitQuatf::Identity();
};