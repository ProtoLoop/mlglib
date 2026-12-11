#include "SceneTypes.h"

#include "Frustum.h"

#include <box3d/Box3D.h>
#include <variant>

namespace
{
/// Returns the world space transformation of the node.
/// Excludes scaling that might be present in the local or ancestor transforms,
/// though scale is applied to the translation component to ensure the world
/// space location is correct.
/// This is used to get the world space transformation of cameras and lights.
TrTransformf GetWsTransform(const SceneNode& camera)
{
    UnitQuatf rotation = camera.GetTransform().R;

    for(const SceneNode* node = camera.GetParent(); node; node = node->GetParent())
    {
        rotation = node->GetTransform().R * rotation;
    }

    const Mat44f& world = camera.GetWsMatrix();

    return TrTransformf//
    {
        .R = rotation,
        .T = Vec3f{ world[3].x, world[3].y, world[3].z },
    };
}
}

/// PhysicsNode

PhysicsNode::PhysicsNode(const SceneNode& sceneNode, const RigidBodyIdentifier rigidBodyId)
    : m_SceneNode(&sceneNode),
      m_RigidBodyId(rigidBodyId)
{
    MLG_ASSERT(!sceneNode.GetParent(), "PhysicsNode must be attached to a root scene node");
}

void
PhysicsNode::ApplyImpulse(const Vec3f& impulse)
{
    const b3Vec3 impulseVec //
        {
            .x = impulse.x,
            .y = impulse.y,
            .z = impulse.z,
        };
    b3Body_ApplyLinearImpulseToCenter(m_RigidBodyId.GetBodyId(), impulseVec, true);
}

void
PhysicsNode::AddForce(const Vec3f& force)
{
    const b3Vec3 forceVec //
        {
            .x = force.x,
            .y = force.y,
            .z = force.z,
        };
    b3Body_ApplyForceToCenter(m_RigidBodyId.GetBodyId(), forceVec, true);
}

Vec3f
PhysicsNode::GetPosition() const
{
    return m_SceneNode->GetTransform().T;
}

UnitQuatf
PhysicsNode::GetRotation() const
{
    return m_SceneNode->GetTransform().R;
}

Vec3f
PhysicsNode::GetLinearVelocity() const
{
    const b3Vec3 vel = b3Body_GetLinearVelocity(m_RigidBodyId.GetBodyId());
    return Vec3f{ vel.x, vel.y, vel.z };
}

void
PhysicsNode::SetLinearVelocity(const Vec3f& velocity)
{
    const b3Vec3 velVec //
        {
            .x = velocity.x,
            .y = velocity.y,
            .z = velocity.z,
        };
    b3Body_SetLinearVelocity(m_RigidBodyId.GetBodyId(), velVec);
}

Vec3f
PhysicsNode::GetAngularVelocity() const
{
    const b3Vec3 angVel = b3Body_GetAngularVelocity(m_RigidBodyId.GetBodyId());
    return Vec3f{ angVel.x, angVel.y, angVel.z };
}

void
PhysicsNode::SetAngularVelocity(const Vec3f& angularVelocity)
{
    const b3Vec3 angVelVec //
        {
            .x = angularVelocity.x,
            .y = angularVelocity.y,
            .z = angularVelocity.z,
        };
    b3Body_SetAngularVelocity(m_RigidBodyId.GetBodyId(), angVelVec);
}

float
PhysicsNode::GetInverseMass() const
{
    return b3Body_GetInverseMass(m_RigidBodyId.GetBodyId());
}

/// ModelNode

ModelNode::ModelNode(const SceneNode& node,
    const BoundingSphere& boundingSphere,
    std::span<const Mesh> meshes,
    const uint32_t firstMeshInstanceIndex)
    : m_Node(&node),
      m_LocalSpaceBoundingSphere(boundingSphere),
      m_Meshes(meshes),
      m_FirstMeshInstanceIndex(firstMeshInstanceIndex)
{
}

/// PointLightNode

PointLightNode::PointLightNode(SceneNode& sceneNode, const RgbColorf& color)
    : m_SceneNode(&sceneNode),
      m_Color(color)
{
}

TrTransformf
PointLightNode::GetWsTransform() const
{
    return ::GetWsTransform(GetSceneNode());
}

/// DirectionalLightNode

DirectionalLightNode::DirectionalLightNode(
    SceneNode& sceneNode, const RgbColorf& color)
    : m_SceneNode(&sceneNode),
      m_Color(color)
{
}

TrTransformf
DirectionalLightNode::GetWsTransform() const
{
    return ::GetWsTransform(GetSceneNode());
}

Vec3f
DirectionalLightNode::GetDirection() const
{
    return GetWsTransform().R * Vec3f::ZAXIS();
}

/// CameraNode

CameraNode::CameraNode(SceneNode& sceneNode)
    : m_SceneNode(&sceneNode),
      m_ProjectionSettings(Projection::Perspective{})
{
}

TrTransformf
CameraNode::GetWsTransform() const
{
    return ::GetWsTransform(GetSceneNode());
}

Result<>
CameraNode::SetProjection(const Projection::Perspective& projection)
{
    MLG_CHECKV(Frustum::ValidateProjection(projection));
    m_ProjectionSettings = projection;
    return Result<>::Ok;
}

Result<>
CameraNode::SetProjection(const Projection::Orthographic& projection)
{
    MLG_CHECKV(Frustum::ValidateProjection(projection));
    m_ProjectionSettings = projection;
    return Result<>::Ok;
}

Result<Frustum>
CameraNode::CreateFrustum(const float aspectRatio) const
{
    MLG_CHECKV(aspectRatio > 0.0f, "Aspect ratio must be positive");

    return std::visit(
        [aspectRatio](auto& settings) -> Result<Frustum>
        {
            if constexpr(std::is_same_v<std::decay_t<decltype(settings)>, std::monostate>)
            {
                MLG_ERROR("Projection settings not specified");
                return Result<>::Error;
            }
            else
            {
                auto updatedSettings = settings;
                updatedSettings.AspectRatio = aspectRatio;
                return Frustum::Create(updatedSettings);
            }
        },
        m_ProjectionSettings);
}