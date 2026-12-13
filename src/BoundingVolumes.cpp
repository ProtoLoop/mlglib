#include "BoundingVolumes.h"

namespace
{
glm::vec3
ComputeMin(const glm::vec3& p0, const glm::vec3& p1)
{
    return //
        {
            std::min(p0.x, p1.x),
            std::min(p0.y, p1.y),
            std::min(p0.z, p1.z),
        };
}

glm::vec3
ComputeMax(const glm::vec3& p0, const glm::vec3& p1)
{
    return //
        {
            std::max(p0.x, p1.x),
            std::max(p0.y, p1.y),
            std::max(p0.z, p1.z),
        };
}

glm::vec3
ComputeCenter(const glm::vec3& p0, const glm::vec3& p1)
{
    const glm::vec3 min = ComputeMin(p0, p1);
    const glm::vec3 max = ComputeMax(p0, p1);
    return min + (max - min) * 0.5f;
}

glm::vec3
ComputeHalfExtents(const glm::vec3& p0, const glm::vec3& p1)
{
    const glm::vec3 min = ComputeMin(p0, p1);
    const glm::vec3 max = ComputeMax(p0, p1);
    return (max - min) * 0.5f;
}
} // namespace

BoundingBox::BoundingBox(const glm::vec3& p0, const glm::vec3& p1) noexcept
    : m_Center(ComputeCenter(p0, p1)),
      m_HalfExtents(ComputeHalfExtents(p0, p1))
{
}

BoundingBox
operator+(const BoundingBox& a, const BoundingBox& b) noexcept // NOLINT(misc-use-internal-linkage)
{
    const glm::vec3 minA = a.GetCenter() - a.GetHalfExtents();
    const glm::vec3 maxA = a.GetCenter() + a.GetHalfExtents();
    const glm::vec3 minB = b.GetCenter() - b.GetHalfExtents();
    const glm::vec3 maxB = b.GetCenter() + b.GetHalfExtents();

    const glm::vec3 min = ComputeMin(minA, minB);
    const glm::vec3 max = ComputeMax(maxA, maxB);

    return BoundingBox(min, max);
}

BoundingBox
BoundingBox::FromVertices(std::span<const Vertex> vertices, std::span<const VertexIndex> indices)
{
    MLG_ABORTIF(vertices.empty(), "Cannot compute bounding box from empty vertex list");
    MLG_ABORTIF(indices.empty(), "Cannot compute bounding box from empty index list");

    const VertexIndex firstIndex = indices[0];

    MLG_ABORTIF(firstIndex >= vertices.size(), "First index out of bounds");

    glm::vec3 min = vertices[firstIndex].pos;
    glm::vec3 max = vertices[firstIndex].pos;

    if(indices.size() > 1)
    {
        for(const VertexIndex index : indices.subspan(1))
        {
            MLG_ABORTIF(index >= vertices.size(), "Index out of bounds");

            const glm::vec3& pos = vertices[index].pos;
            min.x = std::min(min.x, pos.x);
            min.y = std::min(min.y, pos.y);
            min.z = std::min(min.z, pos.z);

            max.x = std::max(max.x, pos.x);
            max.y = std::max(max.y, pos.y);
            max.z = std::max(max.z, pos.z);
        }
    }

    return BoundingBox(min, max);
}

BoundingBox
BoundingBox::FromVertices(std::span<const glm::vec3> vertices)
{
    MLG_ABORTIF(vertices.empty(), "Cannot compute bounding box from empty vertex list");

    glm::vec3 min = vertices[0];
    glm::vec3 max = vertices[0];

    if(vertices.size() > 1)
    {
        for(size_t i = 1; i < vertices.size(); ++i)
        {
            const glm::vec3& pos = vertices[i];
            min.x = std::min(min.x, pos.x);
            min.y = std::min(min.y, pos.y);
            min.z = std::min(min.z, pos.z);

            max.x = std::max(max.x, pos.x);
            max.y = std::max(max.y, pos.y);
            max.z = std::max(max.z, pos.z);
        }
    }

    return BoundingBox(min, max);
}

// BoundingSphere

BoundingSphere
operator+(const BoundingSphere& a, const BoundingSphere& b) noexcept
{
    const glm::vec3 centerOffset = b.GetCenter() - a.GetCenter();
    const float distance = glm::length(centerOffset);

    if(a.GetRadius() >= distance + b.GetRadius())
    {
        // Sphere A fully contains sphere B.
        return a;
    }

    if(b.GetRadius() >= distance + a.GetRadius())
    {
        // Sphere B fully contains sphere A.
        return b;
    }

    // Spheres partially overlap or are disjoint.
    const float newRadius = (distance + a.GetRadius() + b.GetRadius()) * 0.5f;
    const glm::vec3 newCenter =
        a.GetCenter() + (centerOffset * ((newRadius - a.GetRadius()) / distance));
    return BoundingSphere(newCenter, newRadius);
}