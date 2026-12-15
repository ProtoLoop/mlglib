#include "Frustum.h"

#include "BoundingVolumes.h"
#include <glm/geometric.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/matrix.hpp>

namespace
{
glm::vec2
ScreenToNdc(const glm::vec2& screenPos, const uint32_t screenWidth, const uint32_t screenHeight)
{
    const float x = screenPos.x / static_cast<float>(screenWidth);
    const float y = screenPos.y / static_cast<float>(screenHeight);

    return glm::vec2((2.0f * x) - 1.0f, 1.0f - (2.0f * y));
}

glm::vec4
NormalizePlane(const glm::vec4& plane)
{
    return plane / glm::length(glm::vec3(plane));
}
} // namespace

Result<>
Frustum::ValidateProjection(const Projection::Perspective& settings)
{
    MLG_CHECK(settings.Fov.GetValue() > 0 && settings.Fov.GetValue() < std::numbers::pi_v<float>,
        "FOV must be between 0 and 180 degrees");
    MLG_CHECK(settings.NearClip > 0, "Near clip must be greater than 0");
    MLG_CHECK(settings.FarClip > 0, "Far clip must be greater than 0");
    MLG_CHECK(settings.NearClip < settings.FarClip, "Near clip must be less than far clip");
    MLG_CHECK(settings.AspectRatio > 0, "Aspect ratio must be greater than 0");

    return Result<>::Ok;
}
Result<> Frustum::ValidateProjection(const Projection::Orthographic& settings)
{
    MLG_CHECK(settings.Height > 0, "Height must be greater than 0");
    MLG_CHECK(settings.AspectRatio > 0, "Aspect ratio must be greater than 0");
    MLG_CHECK(settings.NearClip > 0, "Near clip must be greater than 0");
    MLG_CHECK(settings.NearClip < settings.FarClip, "Near clip must be less than far clip");

    return Result<>::Ok;
}


Result<Frustum>
Frustum::Create(const Projection::Perspective& settings)
{
    MLG_CHECK(ValidateProjection(settings));

    return Frustum(settings);
}

Result<Frustum>
Frustum::Create(const Projection::Orthographic& settings)
{
    MLG_CHECK(ValidateProjection(settings));

    return Frustum(settings);
}

Result<Frustum>
Frustum::Create(const Projection::Perspective& settings,
    const Rect& selectRect,
    const uint32_t screenWidth,
    const uint32_t screenHeight)
{
    MLG_CHECK(ValidateProjection(settings));
    MLG_CHECK(screenWidth > 0, "Screen width must be non-zero");
    MLG_CHECK(screenHeight > 0, "Screen height must be non-zero");

    return Frustum(settings, selectRect, screenWidth, screenHeight);
}

Frustum::Frustum(const Projection::Perspective& settings)
    : m_Matrix(glm::perspectiveLH_ZO(
          settings.Fov.GetValue(), settings.AspectRatio, settings.NearClip, settings.FarClip))
{
    const glm::vec4 r0(m_Matrix[0][0], m_Matrix[1][0], m_Matrix[2][0], m_Matrix[3][0]);
    const glm::vec4 r1(m_Matrix[0][1], m_Matrix[1][1], m_Matrix[2][1], m_Matrix[3][1]);
    const glm::vec4 r2(m_Matrix[0][2], m_Matrix[1][2], m_Matrix[2][2], m_Matrix[3][2]);
    const glm::vec4 r3(m_Matrix[0][3], m_Matrix[1][3], m_Matrix[2][3], m_Matrix[3][3]);

    m_Planes[kLeft] = NormalizePlane(glm::vec4(r3 + r0));
    m_Planes[kRight] = NormalizePlane(glm::vec4(r3 - r0));
    m_Planes[kTop] = NormalizePlane(glm::vec4(r3 - r1));
    m_Planes[kBottom] = NormalizePlane(glm::vec4(r3 + r1));
    m_Planes[kNear] = NormalizePlane(glm::vec4(r2));
    m_Planes[kFar] = NormalizePlane(glm::vec4(r3 - r2));

    const float tanHalfFov = std::tan(settings.Fov.GetValue() * 0.5f);

    const float nearH = settings.NearClip * tanHalfFov;
    const float nearW = nearH * settings.AspectRatio;
    const float farH = settings.FarClip * tanHalfFov;
    const float farW = farH * settings.AspectRatio;

    m_Corners = //
        {
            glm::vec3{ -nearW, nearH, settings.NearClip },
            glm::vec3{ nearW, nearH, settings.NearClip },
            glm::vec3{ nearW, -nearH, settings.NearClip },
            glm::vec3{ -nearW, -nearH, settings.NearClip },

            glm::vec3{ -farW, farH, settings.FarClip },
            glm::vec3{ farW, farH, settings.FarClip },
            glm::vec3{ farW, -farH, settings.FarClip },
            glm::vec3{ -farW, -farH, settings.FarClip },
        };
}

Frustum::Frustum(const Projection::Orthographic& settings)
    : m_Matrix(glm::orthoLH_ZO(-(settings.Height * settings.AspectRatio * 0.5f),
          (settings.Height * settings.AspectRatio * 0.5f),
          -settings.Height * 0.5f,
          settings.Height * 0.5f,
          settings.NearClip,
          settings.FarClip))
{
    const float halfHeight = settings.Height * 0.5f;
    const float halfWidth = halfHeight * settings.AspectRatio;

    m_Planes[kLeft] = glm::vec4(1, 0, 0, halfWidth);
    m_Planes[kRight] = glm::vec4(-1, 0, 0, halfWidth);
    m_Planes[kTop] = glm::vec4(0, -1, 0, halfHeight);
    m_Planes[kBottom] = glm::vec4(0, 1, 0, halfHeight);
    m_Planes[kNear] = glm::vec4(0, 0, 1, -settings.NearClip);
    m_Planes[kFar] = glm::vec4(0, 0, -1, settings.FarClip);

    m_Corners = //
        {
            glm::vec3{ -halfWidth, halfHeight, settings.NearClip },
            glm::vec3{ halfWidth, halfHeight, settings.NearClip },
            glm::vec3{ halfWidth, -halfHeight, settings.NearClip },
            glm::vec3{ -halfWidth, -halfHeight, settings.NearClip },

            glm::vec3{ -halfWidth, halfHeight, settings.FarClip },
            glm::vec3{ halfWidth, halfHeight, settings.FarClip },
            glm::vec3{ halfWidth, -halfHeight, settings.FarClip },
            glm::vec3{ -halfWidth, -halfHeight, settings.FarClip },
        };
}

Frustum::Frustum(const Projection::Perspective& settings,
    const Rect& selectRect,
    const uint32_t screenWidth,
    const uint32_t screenHeight)
    : m_Matrix(glm::perspectiveLH_ZO(
          settings.Fov.GetValue(), settings.AspectRatio, settings.NearClip, settings.FarClip))
{
    uint32_t srcW = screenWidth, scrH = screenHeight;
    if(!MLG_VERIFY(screenWidth > 0, "Screen width must be non-zero"))
    {
        srcW = 1;
    }
    if(!MLG_VERIFY(screenHeight > 0, "Screen height must be non-zero"))
    {
        scrH = 1;
    }
    // Screen space points.
    const glm::vec2 p00(static_cast<float>(selectRect.GetX()), static_cast<float>(selectRect.GetY()));
    const glm::vec2 p11 = p00
        + glm::vec2(static_cast<float>(selectRect.GetWidth()),
            static_cast<float>(selectRect.GetHeight()));
    const glm::vec2 p01(p00.x, p11.y);
    const glm::vec2 p10(p11.x, p00.y);

    // Normalized device coordinates.
    const glm::vec2 ndc00 = ScreenToNdc(p00, srcW, scrH);
    const glm::vec2 ndc11 = ScreenToNdc(p11, srcW, scrH);
    const glm::vec2 ndc01 = ScreenToNdc(p01, srcW, scrH);
    const glm::vec2 ndc10 = ScreenToNdc(p10, srcW, scrH);

    // Unprojected rays in camera space.
    const float tanHalfFov = std::tan(settings.Fov.GetValue() * 0.5f);
    const float aspect = settings.AspectRatio;
    const float xScale = aspect * tanHalfFov;
    const glm::vec3 ray00 = glm::vec3(ndc00.x * xScale, ndc00.y * tanHalfFov, 1);
    const glm::vec3 ray11 = glm::vec3(ndc11.x * xScale, ndc11.y * tanHalfFov, 1);
    const glm::vec3 ray01 = glm::vec3(ndc01.x * xScale, ndc01.y * tanHalfFov, 1);
    const glm::vec3 ray10 = glm::vec3(ndc10.x * xScale, ndc10.y * tanHalfFov, 1);

    // Frustum plane normals in local space.
    const glm::vec3 leftNormal = glm::normalize(glm::cross(ray00, ray01));
    const glm::vec3 rightNormal = glm::normalize(glm::cross(ray11, ray10));
    const glm::vec3 topNormal = glm::normalize(glm::cross(ray10, ray00));
    const glm::vec3 bottomNormal = glm::normalize(glm::cross(ray01, ray11));

    // Frustum planes in local space.
    m_Planes[kLeft] = glm::vec4(leftNormal, 0);
    m_Planes[kRight] = glm::vec4(rightNormal, 0);
    m_Planes[kTop] = glm::vec4(topNormal, 0);
    m_Planes[kBottom] = glm::vec4(bottomNormal, 0);
    m_Planes[kNear] = glm::vec4(0, 0, 1, -settings.NearClip);
    m_Planes[kFar] = glm::vec4(0, 0, -1, settings.FarClip);

    m_Corners = //
        {
            ray00 * settings.NearClip,
            ray10 * settings.NearClip,
            ray11 * settings.NearClip,
            ray01 * settings.NearClip,

            ray00 * settings.FarClip,
            ray10 * settings.FarClip,
            ray11 * settings.FarClip,
            ray01 * settings.FarClip,
        };
}

Frustum
Frustum::Transform(const TrTransformf& transform) const
{
    return Transform(transform.ToMatrix());
}

Frustum
Frustum::Transform(const glm::mat4x4& transform) const
{
    const glm::mat4x4& invTranspose = glm::transpose(glm::inverse(transform));

    const std::array<glm::vec3, kNumCorners> transformedCorners = //
        {
            glm::vec3(transform * glm::vec4(m_Corners[0], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[1], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[2], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[3], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[4], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[5], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[6], 1)),
            glm::vec3(transform * glm::vec4(m_Corners[7], 1)),
        };

    return Frustum(NormalizePlane(invTranspose * m_Planes[kLeft]),
        NormalizePlane(invTranspose * m_Planes[kRight]),
        NormalizePlane(invTranspose * m_Planes[kTop]),
        NormalizePlane(invTranspose * m_Planes[kBottom]),
        NormalizePlane(invTranspose * m_Planes[kNear]),
        NormalizePlane(invTranspose * m_Planes[kFar]),
        m_Matrix,
        transformedCorners);
}

Frustum::ContainsResult
Frustum::Contains(const BoundingSphere& sphere) const
{
    const glm::vec4 pos4(sphere.GetCenter(), 1);
    const float radius = sphere.GetRadius();

    ContainsResult result = ContainsResult::Inside;

    for(const glm::vec4& plane : m_Planes)
    {
        const float distance = glm::dot(plane, pos4);

        if(distance <= -radius)
        {
            return Frustum::ContainsResult::Outside;
        }

        if(distance < radius)
        {
            result = Frustum::ContainsResult::Intersects;
        }
    }

    return result;
}