#include "VecMath.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <limits>

template<typename T>
glm::mat<4, 4, T>
UnitQuat<T>::ToMatrix() const noexcept
{
    const T xx = m_Vec.x * m_Vec.x;
    const T yy = m_Vec.y * m_Vec.y;
    const T zz = m_Vec.z * m_Vec.z;
    const T xy = m_Vec.x * m_Vec.y;
    const T xz = m_Vec.x * m_Vec.z;
    const T yz = m_Vec.y * m_Vec.z;
    const T wx = m_Vec.w * m_Vec.x;
    const T wy = m_Vec.w * m_Vec.y;
    const T wz = m_Vec.w * m_Vec.z;

    // Column-major 4x4 rotation matrix
    return glm::mat<4, 4, T>//
    {
        glm::vec<4, T>(1 - (2 * (yy + zz)), 2 * (xy + wz), 2 * (xz - wy), 0),
        glm::vec<4, T>(2 * (xy - wz), 1 - (2 * (xx + zz)), 2 * (yz + wx), 0),
        glm::vec<4, T>(2 * (xz + wy), 2 * (yz - wx), 1 - (2 * (xx + yy)), 0),
        glm::vec<4, T>(0, 0, 0, 1),
    };
}

template<typename NumType>
glm::mat<4, 4, NumType>
TrTransform<NumType>::ToMatrix() const noexcept
{
    glm::mat<4, 4, NumType> M = R.ToMatrix();
    M[3] = glm::vec<4, NumType>(T, 1);
    return M;
}

template<typename NumType>
TrTransform<NumType>
TrTransform<NumType>::Inverse() const noexcept
{
    const UnitQuat<NumType> r = R.Inverse();

    const TrTransform result(r, -(r * T));

    return result;
}

template<typename NumType>
glm::mat<4, 4, NumType>
TrsTransform<NumType>::ToMatrix() const noexcept
{
    glm::mat<4, 4, NumType> M = R.ToMatrix();
    M[0] *= S.x;
    M[1] *= S.y;
    M[2] *= S.z;
    M[3] = glm::vec<4, NumType>(T, 1);
    return M;
}

template<typename NumType>
Result<TrsTransform<NumType>>
TrsTransform<NumType>::FromMatrix(const glm::mat<4, 4, NumType>& mat) noexcept
{
    glm::qua<NumType> q{};
    glm::vec<3, NumType> scale{}, trans{}, skew{};
    glm::vec<4, NumType> persp{};

    // GLM’s absolute determinant threshold can reject valid small-scale transforms.
    // Normalize the basis vectors before decomposition.
    glm::vec<3, NumType> b0 = { mat[0] };
    glm::vec<3, NumType> b1 = {mat[1]};
    glm::vec<3, NumType> b2 = {mat[2]};
    const NumType len0 = glm::length(b0);
    const NumType len1 = glm::length(b1);
    const NumType len2 = glm::length(b2);
    MLG_CHECK(len0 > 0 && len1 > 0 && len2 > 0, "Matrix has zero scale component");
    MLG_CHECK(std::isfinite(len0) && std::isfinite(len1) && std::isfinite(len2),
        "Matrix has non-finite scale component");
    b0 /= len0;
    b1 /= len1;
    b2 /= len2;
    const glm::mat<4, 4, NumType> normMat = glm::mat<4, 4, NumType> //
        {
            glm::vec<4, NumType>(b0, 0),
            glm::vec<4, NumType>(b1, 0),
            glm::vec<4, NumType>(b2, 0),
            mat[3],
        };
    const bool success = glm::decompose(normMat, scale, q, trans, skew, persp);
    MLG_CHECK(success, "Failed to decompose matrix");

    // Restore the original basis-vector lengths to the decomposed scale.
    return TrsTransform<NumType> //
        {
            .R = UnitQuat<NumType>(q.x, q.y, q.z, q.w),
            .T = trans,
            .S = scale * glm::vec<3, NumType>(len0, len1, len2),
        };
}

Rect::Rect(const RectParams& params) noexcept
    : m_X(params.X),
      m_Y(params.Y),
      m_Width(params.Width),
      m_Height(params.Height)
{
    if(!MLG_VERIFY(m_Width > 0, "Width must be non-zero"))
    {
        m_Width = 1;
    }

    if(!MLG_VERIFY(m_Height > 0, "Height must be non-zero"))
    {
        m_Height = 1;
    }

#ifndef NDEBUG
    constexpr int kMax = std::numeric_limits<int>::max();
#endif

    MLG_ASSERT(m_Width <= static_cast<unsigned>(kMax) && m_X <= kMax - static_cast<int>(m_Width),
        "Right edge exceeds the int range");

    MLG_ASSERT(m_Height <= static_cast<unsigned>(kMax) && m_Y <= kMax - static_cast<int>(m_Height),
        "Bottom edge exceeds the int range");
}

bool
Rect::Contains(const Point2d& point) const noexcept
{
    return point.GetX() >= m_X
        && point.GetX() < m_X + static_cast<int>(m_Width)
        && point.GetY() >= m_Y
        && point.GetY() < m_Y + static_cast<int>(m_Height);
}

bool
Rect::Contains(const Rect& other) const noexcept
{
    return other.m_X >= m_X
        && other.m_X + static_cast<int>(other.m_Width) <= m_X + static_cast<int>(m_Width)
        && other.m_Y >= m_Y
        && other.m_Y + static_cast<int>(other.m_Height) <= m_Y + static_cast<int>(m_Height);
}

bool
Rect::Intersects(const Rect& other) const noexcept
{
    return other.m_X < m_X + static_cast<int>(m_Width)
        && other.m_X + static_cast<int>(other.m_Width) > m_X
        && other.m_Y < m_Y + static_cast<int>(m_Height)
        && other.m_Y + static_cast<int>(other.m_Height) > m_Y;
}

Rect
Rect::Intersect(const Rect& other) const noexcept
{
    const int x0 = std::max(m_X, other.m_X);
    const int y0 = std::max(m_Y, other.m_Y);
    const int x1 =
        std::min(m_X + static_cast<int>(m_Width), other.m_X + static_cast<int>(other.m_Width));
    const int y1 =
        std::min(m_Y + static_cast<int>(m_Height), other.m_Y + static_cast<int>(other.m_Height));

    if(x1 <= x0 || y1 <= y0)
    {
        return Rect({ .X = 0, .Y = 0, .Width = 0, .Height = 0 });
    }

    return Rect({ .X = x0,
        .Y = y0,
        .Width = static_cast<unsigned>(x1 - x0),
        .Height = static_cast<unsigned>(y1 - y0) });
}

template glm::mat4x4 UnitQuat<float>::ToMatrix() const noexcept;

template glm::mat4x4 TrTransform<float>::ToMatrix() const noexcept;
template TrTransform<float> TrTransform<float>::Inverse() const noexcept;
template glm::mat4x4 TrsTransform<float>::ToMatrix() const noexcept;
template Result<TrsTransform<float>> TrsTransform<float>::FromMatrix(const glm::mat4x4& mat) noexcept;
