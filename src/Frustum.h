#pragma once

#include "Projection.h"
#include "Result.h"
#include "VecMath.h"

#include <array>

class BoundingSphere;

/// Represents a view frustum defined by a camera's projection and optionally a selection rectangle
/// in screen space. Upon construction the frustum is in local space. Call Transform() to move the
/// frustum into world space or any other desired space.
class Frustum
{
    constexpr static size_t kNumCorners = 8;
public:
    Frustum() : Frustum(Projection::Perspective{}) {}

    static Result<> ValidateProjection(const Projection::Perspective& settings);
    static Result<> ValidateProjection(const Projection::Orthographic& settings);

    /// Create a frustum from a perspective projection.
    static Result<Frustum> Create(const Projection::Perspective& settings);

    /// Create a frustum from an orthographic projection.
    static Result<Frustum> Create(const Projection::Orthographic& settings);

    /// Create a frustum from a perspective projection and a selection rectangle in screen space.
    static Result<Frustum> Create(const Projection::Perspective& settings,
        const Rect& selectRect,
        const uint32_t screenWidth,
        const uint32_t screenHeight);

    enum class ContainsResult
    {
        Outside,
        Intersects,
        Inside,
    };

    /// Transform the frustum into the space defined by the transform.
    Frustum Transform(const TrTransformf& transform) const;

    /// Transform the frustum into the space defined by the transform matrix.
    Frustum Transform(const glm::mat4x4& transform) const;

    glm::mat4x4 GetMatrix() const { return m_Matrix; }

    /// Check if the given bounding sphere is inside, outside, or intersects the frustum.
    /// The bounding sphere must be in the same space as the frustum.
    ContainsResult Contains(const BoundingSphere& sphere) const;

    const glm::vec4& GetLeft() const { return m_Planes[kLeft]; }
    const glm::vec4& GetRight() const { return m_Planes[kRight]; }
    const glm::vec4& GetTop() const { return m_Planes[kTop]; }
    const glm::vec4& GetBottom() const { return m_Planes[kBottom]; }
    const glm::vec4& GetNear() const { return m_Planes[kNear]; }
    const glm::vec4& GetFar() const { return m_Planes[kFar]; }

    const std::array<glm::vec3, kNumCorners>& GetCorners() const { return m_Corners; }

private:
    constexpr static size_t kLeft = 0;
    constexpr static size_t kRight = 1;
    constexpr static size_t kTop = 2;
    constexpr static size_t kBottom = 3;
    constexpr static size_t kNear = 4;
    constexpr static size_t kFar = 5;
    constexpr static size_t kNumPlanes = 6;

    /// Construct a frustum from a perspective projection.
    explicit Frustum(const Projection::Perspective& settings);

    /// Construct a frustum from an orthographic projection.
    explicit Frustum(const Projection::Orthographic& settings);

    /// Construct a frustum from a projection and a selection rectangle in screen space.
    Frustum(const Projection::Perspective& settings,
        const Rect& selectRect,
        const uint32_t screenWidth,
        const uint32_t screenHeight);

    Frustum(const glm::vec4& left,
        const glm::vec4& right,
        const glm::vec4& top,
        const glm::vec4& bottom,
        const glm::vec4& near,
        const glm::vec4& far,
        const glm::mat4x4& matrix,
        const std::array<glm::vec3, kNumCorners>& corners)
        : m_Planes{ left, right, top, bottom, near, far },
          m_Matrix(matrix),
          m_Corners(corners)
    {
    }

    glm::vec4 m_Planes[kNumPlanes]{};

    glm::mat4x4 m_Matrix{ 1 };
    std::array<glm::vec3, kNumCorners> m_Corners{};
};