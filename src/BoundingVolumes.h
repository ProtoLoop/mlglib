#pragma once

#include "VecMath.h"
#include "Vertex.h"

#include <span>

class BoundingBox
{
public:
    BoundingBox() = delete;

    BoundingBox(const glm::vec3& p0, const glm::vec3& p1) noexcept;

    const glm::vec3& GetCenter() const { return m_Center; }

    const glm::vec3& GetHalfExtents() const { return m_HalfExtents; }

    // Merge two bounding boxes into a new bounding box that encompasses both.
    friend BoundingBox operator+(const BoundingBox& a, const BoundingBox& b) noexcept;

    friend BoundingBox operator*(const TrsTransformf& transform, const BoundingBox& a) noexcept
    {
        BoundingBox result = a;
        result.m_Center = transform * result.m_Center;
        return result;
    }

    friend BoundingBox operator*(const glm::mat4x4& transform, const BoundingBox& a) noexcept
    {
        const glm::vec4 center4 = transform * glm::vec4(a.m_Center, 1.0f);
        BoundingBox result = a;
        result.m_Center = glm::vec3(center4.x, center4.y, center4.z);
        return result;
    }

    // Compound merge two bounding boxes.
    BoundingBox& operator+=(const BoundingBox& other) noexcept { return *this = *this + other; }

    static BoundingBox FromVertices(std::span<const Vertex> vertices,
        std::span<const VertexIndex> indices);

    static BoundingBox FromVertices(std::span<const glm::vec3> vertices);

private:
    glm::vec3 m_Center;
    glm::vec3 m_HalfExtents;
};

class BoundingSphere
{
public:
    BoundingSphere() = delete;

    BoundingSphere(const glm::vec3& center, const float radius) noexcept
        : m_Center(center),
          m_Radius(radius)
    {
        MLG_ABORTIF(radius <= 0.0f, "Bounding sphere radius must be positive");
    }

    explicit BoundingSphere(const BoundingBox& bbox)
        : m_Center(bbox.GetCenter()),
          m_Radius(glm::length(bbox.GetHalfExtents()))
    {
    }

    const glm::vec3& GetCenter() const { return m_Center; }

    float GetRadius() const { return m_Radius; }

    bool Overlaps(const BoundingSphere& other) const
    {
        const float minSeparation = m_Radius + other.m_Radius;
        const float minSeparationSq = minSeparation * minSeparation;
        const glm::vec3 dPos = other.m_Center - m_Center;
        const float dPosSq = glm::dot(dPos, dPos);
        return dPosSq < minSeparationSq;
    }

    // Merge two bounding spheres into a new bounding sphere that encompasses both.
    friend BoundingSphere operator+(const BoundingSphere& a, const BoundingSphere& b) noexcept;

    friend BoundingSphere operator*(const TrsTransformf& transform,
        const BoundingSphere& a) noexcept
    {
        BoundingSphere result = a;
        result.m_Center = transform * result.m_Center;
        return result;
    }

    friend BoundingSphere operator*(const glm::mat4x4& transform, const BoundingSphere& a) noexcept
    {
        const glm::vec4 center4 = transform * glm::vec4(a.m_Center, 1.0f);
        BoundingSphere result = a;
        result.m_Center = glm::vec3(center4.x, center4.y, center4.z);
        return result;
    }

    // Compound merge two bounding spheres.
    BoundingSphere& operator+=(const BoundingSphere& other) noexcept
    {
        return *this = *this + other;
    }

private:
    glm::vec3 m_Center;
    float m_Radius;
};