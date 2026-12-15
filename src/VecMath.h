#pragma once

#include "Log.h"
#include "Result.h"

#include <cmath>
#include <cstddef>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <limits>
#include <numbers>

// For binary operators we prefer friend functions to allow for implicit conversions on both sides
// of the operator. For example:
//     glm::vec3 v(1.0f, 2.0f, 3.0f);
//     glm::vec3 result = 2.0f * v; // Implicitly converts 2.0f to glm::vec3(2.0f, 2.0f, 2.0f) and
//     calls operator*(glm::vec3, glm::vec3)

// That's just an example.  In general it's an anti pattern to allow implicit conversions.
// But in cases where we do have implicit conversions we want binary operators to work.

template<typename T>
class Radians
{
private:
    static_assert(std::is_floating_point_v<T>, "Radians requires a floating-point type");

    static constexpr T TWO_PI = 2 * std::numbers::pi_v<T>;
    static constexpr T PI = std::numbers::pi_v<T>;
    static constexpr T eps = T(8) * std::numeric_limits<T>::epsilon() * TWO_PI;

    // Wraps the input value to the range [0, 2π)
    constexpr static T Wrap(const T value) noexcept
    {
        const T r = value - (std::floor(value / TWO_PI) * TWO_PI);

        if((r >= TWO_PI - eps) || (std::abs(r) < eps))
        {
            return T{ 0 };
        }

        return r;
    }

    constexpr static T Limit(const T value) noexcept
    {
        constexpr T kLimit = 1000 * TWO_PI;

        T newValue = value;

        while(newValue > kLimit)
        {
            newValue -= kLimit;
        }

        while(newValue < -kLimit)
        {
            newValue += kLimit;
        }

        return newValue;
    }

    struct PrivateCtorTag
    {
    };

    static constexpr PrivateCtorTag kPrivateCtorTag{};

    constexpr Radians(const uint32_t value, PrivateCtorTag) noexcept
        : m_Value(value)
    {
    }

public:
    using ValueType = T;

    constexpr Radians() = default;

    explicit constexpr Radians(const T value) noexcept
        : Radians(ToRep(value), kPrivateCtorTag)
    {
    }

    constexpr Radians<T>& operator=(const T value) noexcept { return *this = Radians(value); }

    static constexpr Radians<T> FromDegrees(const T degrees) noexcept
    {
        return Radians<T>(degrees * std::numbers::pi_v<T> / 180);
    }

    constexpr T ToDegrees() const noexcept
    {
        return FromRep(m_Value) * 180 / std::numbers::pi_v<T>;
    }

    T Sin() const noexcept { return std::sin(FromRep(m_Value)); }

    T Cos() const noexcept { return std::cos(FromRep(m_Value)); }

    T Tan() const noexcept { return std::tan(FromRep(m_Value)); }

    constexpr friend Radians<T> operator+(const Radians<T> a, const Radians<T> b) noexcept
    {
        return Radians<T>(a.m_Value + b.m_Value, kPrivateCtorTag);
    }

    constexpr friend Radians<T> operator+(const Radians<T> a, const T b) noexcept
    {
        return Radians<T>(a.m_Value + ToRep(b), kPrivateCtorTag);
    }

    constexpr friend Radians<T> operator+(const T a, const Radians<T> b) noexcept { return b + a; }

    constexpr friend Radians<T> operator-(const Radians<T> a, const Radians<T> b) noexcept
    {
        return Radians<T>(a.m_Value - b.m_Value, kPrivateCtorTag);
    }

    constexpr friend Radians<T> operator-(const Radians<T> a, const T b) noexcept
    {
        return Radians<T>(a.m_Value - ToRep(b), kPrivateCtorTag);
    }

    constexpr friend Radians<T> operator-(const T a, const Radians<T> b) noexcept
    {
        return -(b - a);
    }

    constexpr friend Radians<T> operator*(const Radians<T> a, const T b) noexcept
    {
        return Radians<T>(static_cast<RepType>(std::llround(static_cast<T>(a.m_Value) * b)),
            kPrivateCtorTag);
    }

    constexpr friend Radians<T> operator*(const T a, const Radians<T> b) noexcept { return b * a; }

    constexpr friend Radians<T> operator-(const Radians<T> a) noexcept
    {
        return Radians<T>(0u - a.m_Value, kPrivateCtorTag);
    }

    constexpr Radians<T>& operator+=(const Radians<T> other) noexcept
    {
        return *this = *this + other;
    }

    constexpr Radians<T>& operator+=(const T other) noexcept { return *this = *this + other; }

    constexpr Radians<T>& operator-=(const Radians<T> other) noexcept
    {
        return *this = *this - other;
    }

    constexpr Radians<T>& operator-=(const T other) noexcept { return *this = *this - other; }

    constexpr Radians<T>& operator*=(const T other) noexcept { return *this = *this * other; }

    constexpr friend bool operator==(const Radians<T> a, const Radians<T> b) noexcept
    {
        return a.m_Value == b.m_Value;
    }

    constexpr friend bool operator==(const Radians<T> a, const T b) noexcept
    {
        return a.m_Value == ToRep(b);
    }

    constexpr friend bool operator==(const T a, const Radians<T> b) noexcept { return b == a; }

    constexpr T GetValue() const noexcept { return FromRep(m_Value); }

private:
    using RepType = uint32_t;

    static constexpr T kFullTurn = 2 * std::numbers::pi_v<T>;
    static constexpr T kScale = 4294967296 / kFullTurn;    // 2^32 / 2π
    static constexpr T kInvScale = kFullTurn / 4294967296; // 2π / 2^32

    constexpr static RepType ToRep(const T value) noexcept
    {
        return static_cast<RepType>(Wrap(Limit(value)) * kScale);
    }

    constexpr static T FromRep(const RepType value) noexcept
    {
        return static_cast<T>(value) * kInvScale;
    }

    RepType m_Value{ 0 };
};

template<typename T>
class UnitQuat
{
    static_assert(std::is_floating_point_v<T>, "Quat requires a floating-point type");

public:
    using ValueType = T;

    static constexpr UnitQuat Identity() noexcept
    {
        UnitQuat result{};
        result.m_Vec = glm::vec<4, T>{ T{ 0 }, T{ 0 }, T{ 0 }, T{ 1 } };
        return result;
    }

    constexpr UnitQuat() = default;

    constexpr UnitQuat(T x, T y, T z, T w) noexcept
        : UnitQuat(glm::vec<4, T>(x, y, z, w))
    {
    }

    constexpr explicit UnitQuat(const T (&arr)[4]) noexcept
        : UnitQuat(glm::vec<4, T>(arr[0], arr[1], arr[2], arr[3]))
    {
    }

    constexpr explicit UnitQuat(const glm::vec<4, T>& v) noexcept
        : m_Vec(glm::normalize(v))
    {
    }

    constexpr UnitQuat(const Radians<T> angle, const glm::vec<3, T>& axis) noexcept
    {
        const Radians<T> ao2 = angle * T{ 0.5 };
        const T s = ao2.Sin();
        m_Vec.x = axis.x * s;
        m_Vec.y = axis.y * s;
        m_Vec.z = axis.z * s;
        m_Vec.w = ao2.Cos();
    }

    /// Aligns local +Z with direction and keeps local +Y as close to world +Y as possible.
    /// When 1 - abs(normalized direction.y) <= 1e-6, instead keeps local +X
    /// as close to world +X as possible. Switching preferences can cause a roll discontinuity.
    /// Invalid directions or lengths <= 1e-6 trigger verification and return identity.
    static UnitQuat FromZDirection(const glm::vec<3, T>& direction)
    {
        constexpr T kMinLength = static_cast<T>(1e-6);
        constexpr T kPoleTolerance = static_cast<T>(1e-6);
        const T len = std::hypot(direction.x, direction.y, direction.z);

        if(!MLG_VERIFY(std::isfinite(len) && len > kMinLength,
               "Direction must have a finite length greater than 1e-6"))
        {
            return UnitQuat::Identity();
        }

        const glm::vec<3, T> forward = direction / len;
        glm::vec<3, T> right{};
        glm::vec<3, T> up{};
        if(T{ 1 } - std::abs(forward.y) > kPoleTolerance)
        {
            // Project world +Y onto the plane perpendicular to forward by
            // constructing right first, then the closest perpendicular up axis.
            right = glm::normalize(glm::cross(glm::vec<3, T>{ 0, 1, 0 }, forward));
            up = glm::cross(forward, right);
        }
        else
        {
            // Near either Y pole, world +Y cannot reliably determine roll.
            // Prefer world +X as right instead, without changing forward.
            up = glm::normalize(glm::cross(forward, glm::vec<3, T>{ 1, 0, 0 }));
            right = glm::cross(up, forward);
        }

        return FromBasis(right, up, forward);
    }

    /// Creates a rotation from its local X, Y, and Z axes expressed in world space.
    /// The axes must be unit length, mutually perpendicular, and describe a rotation,
    /// not a reflection. They are the columns of the corresponding rotation matrix.
    static UnitQuat FromBasis(
        const glm::vec<3, T>& right, const glm::vec<3, T>& up, const glm::vec<3, T>& forward)
    {
        // Choose a well-conditioned component when converting to a quaternion,
        // including for half-turns such as facing -Z.
        // The four branches avoid dividing by a quaternion component near zero.
        const T trace = right.x + up.y + forward.z;
        if(trace > T{ 0 })
        {
            const T s = std::sqrt(trace + T{ 1 }) * T{ 2 };
            return UnitQuat((up.z - forward.y) / s,
                (forward.x - right.z) / s,
                (right.y - up.x) / s,
                T{ 0.25 } * s);
        }
        if(right.x > up.y && right.x > forward.z)
        {
            const T s = std::sqrt(T{ 1 } + right.x - up.y - forward.z) * T{ 2 };
            return UnitQuat(T{ 0.25 } * s,
                (up.x + right.y) / s,
                (forward.x + right.z) / s,
                (up.z - forward.y) / s);
        }
        if(up.y > forward.z)
        {
            const T s = std::sqrt(T{ 1 } + up.y - right.x - forward.z) * T{ 2 };
            return UnitQuat((up.x + right.y) / s,
                T{ 0.25 } * s,
                (forward.y + up.z) / s,
                (forward.x - right.z) / s);
        }

        const T s = std::sqrt(T{ 1 } + forward.z - right.x - up.y) * T{ 2 };
        return UnitQuat((forward.x + right.z) / s,
            (forward.y + up.z) / s,
            T{ 0.25 } * s,
            (right.y - up.x) / s);
    }

    glm::mat<4, 4, T> ToMatrix() const noexcept;

    constexpr UnitQuat Conjugate() const noexcept
    {
        return UnitQuat(-m_Vec.x, -m_Vec.y, -m_Vec.z, m_Vec.w);
    }

    constexpr UnitQuat Inverse() const noexcept { return Conjugate(); }

    constexpr UnitQuat Lerp(const UnitQuat& that, T t) const noexcept
    {
        return UnitQuat(m_Vec + ((that.m_Vec - m_Vec) * t));
    }

    constexpr glm::vec<4, T> ToVector() const noexcept { return m_Vec; }

    constexpr friend bool operator==(const UnitQuat& a, const UnitQuat& b) noexcept
    {
        return a.m_Vec == b.m_Vec;
    }

    constexpr friend glm::vec<3, T> operator*(const UnitQuat& q, const glm::vec<3, T>& vec) noexcept
    {
        // Assumes a unit quaternion.
        const glm::vec<3, T> u{ q.m_Vec.x, q.m_Vec.y, q.m_Vec.z };
        const glm::vec<3, T> t = glm::cross(u, vec) * T{ 2 };
        return vec + (q.m_Vec.w * t) + glm::cross(u, t);
    }

    constexpr friend UnitQuat operator*(const UnitQuat& a, const UnitQuat& b) noexcept
    {
        return UnitQuat((a.m_Vec.w * b.m_Vec.x)
                + (a.m_Vec.x * b.m_Vec.w)
                + (a.m_Vec.y * b.m_Vec.z)
                - (a.m_Vec.z * b.m_Vec.y),
            (a.m_Vec.w * b.m_Vec.y)
                - (a.m_Vec.x * b.m_Vec.z)
                + (a.m_Vec.y * b.m_Vec.w)
                + (a.m_Vec.z * b.m_Vec.x),
            (a.m_Vec.w * b.m_Vec.z)
                + (a.m_Vec.x * b.m_Vec.y)
                - (a.m_Vec.y * b.m_Vec.x)
                + (a.m_Vec.z * b.m_Vec.w),
            (a.m_Vec.w * b.m_Vec.w)
                - (a.m_Vec.x * b.m_Vec.x)
                - (a.m_Vec.y * b.m_Vec.y)
                - (a.m_Vec.z * b.m_Vec.z));
    }

    constexpr friend UnitQuat operator+(const UnitQuat& a, const UnitQuat& b) noexcept
    {
        return UnitQuat(a.m_Vec + b.m_Vec);
    }

    constexpr friend UnitQuat operator-(const UnitQuat& a) noexcept { return UnitQuat(-a.m_Vec); }

    constexpr UnitQuat& operator*=(const UnitQuat& that) noexcept { return (*this = *this * that); }

    constexpr UnitQuat& operator+=(const UnitQuat& that) noexcept { return (*this = *this + that); }

private:
    glm::vec<4, T> m_Vec;
};

template<typename NumType>
class TrsTransform;

template<typename NumType>
class TrTransform
{
    static_assert(std::is_floating_point_v<NumType>, "TrTransform requires a floating-point type");

public:
    using ValueType = NumType;

    UnitQuat<NumType> R{ Radians<NumType>{ 0 }, glm::vec<3, NumType>{ 0, 1, 0 } };
    glm::vec<3, NumType> T{ 0 };

    static constexpr TrTransform Identity() noexcept
    {
        return TrTransform{ UnitQuat<NumType>::Identity(), glm::vec<3, NumType>{ 0 } };
    }

    glm::mat<4, 4, NumType> ToMatrix() const noexcept;

    TrsTransform<NumType> ToTrsTransform() const noexcept;

    [[nodiscard]] TrTransform Inverse() const noexcept;

    constexpr glm::vec<3, NumType> LocalXAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 1, 0, 0 });
    }

    constexpr glm::vec<3, NumType> LocalYAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 0, 1, 0 });
    }

    constexpr glm::vec<3, NumType> LocalZAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 0, 0, 1 });
    }

    constexpr friend glm::vec<3, NumType> operator*(const TrTransform& transform,
        const glm::vec<3, NumType>& point) noexcept
    {
        return (transform.R * point) + transform.T;
    }

    constexpr friend bool operator==(const TrTransform& a, const TrTransform& b) noexcept
    {
        return a.R == b.R && a.T == b.T;
    }
};

template<typename NumType>
class TrsTransform
{
    static_assert(std::is_floating_point_v<NumType>, "TrsTransform requires a floating-point type");

public:
    using ValueType = NumType;

    UnitQuat<NumType> R{ Radians<NumType>{ 0 }, glm::vec<3, NumType>{ 0, 1, 0 } };
    glm::vec<3, NumType> T{ 0 };
    glm::vec<3, NumType> S{ 1 };

    static constexpr TrsTransform Identity() noexcept
    {
        return TrsTransform{ UnitQuat<NumType>::Identity(),
            glm::vec<3, NumType>{ 0 },
            glm::vec<3, NumType>{ 1 } };
    }

    static Result<TrsTransform> FromMatrix(const glm::mat<4, 4, NumType>& mat) noexcept;

    glm::mat<4, 4, NumType> ToMatrix() const noexcept;

    TrTransform<NumType> ToTrTransform() const noexcept { return TrTransform<NumType>{ R, T }; }

    constexpr glm::vec<3, NumType> LocalXAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 1, 0, 0 });
    }

    constexpr glm::vec<3, NumType> LocalYAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 0, 1, 0 });
    }

    constexpr glm::vec<3, NumType> LocalZAxis() const noexcept
    {
        return glm::normalize(R * glm::vec<3, NumType>{ 0, 0, 1 });
    }

    constexpr friend glm::vec<3, NumType> operator*(const TrsTransform<NumType>& transform,
        const glm::vec<3, NumType>& point) noexcept
    {
        return (transform.R * (point * transform.S)) + transform.T;
    }

    constexpr friend bool operator==(const TrsTransform<NumType>& a,
        const TrsTransform<NumType>& b) noexcept
    {
        return a.R == b.R && a.T == b.T && a.S == b.S;
    }
};

template<typename NumType>
TrsTransform<NumType>
TrTransform<NumType>::ToTrsTransform() const noexcept
{
    return TrsTransform<NumType>{ R, T, glm::vec<3, NumType>{ 1 } };
}

class Dimension2d
{
public:
    constexpr Dimension2d(const unsigned width, const unsigned height)
        : m_Width(width),
          m_Height(height)
    {
    }

    constexpr unsigned GetWidth() const { return m_Width; }
    constexpr unsigned GetHeight() const { return m_Height; }

    constexpr float GetAspectRatio() const
    {
        if(!MLG_VERIFY(m_Height != 0, "Height must be non-zero to compute aspect ratio"))
        {
            return 1;
        }

        return static_cast<float>(m_Width) / static_cast<float>(m_Height);
    }

    constexpr friend bool operator==(const Dimension2d& a, const Dimension2d& b) noexcept
    {
        return a.m_Width == b.m_Width && a.m_Height == b.m_Height;
    }

private:
    unsigned m_Width;
    unsigned m_Height;
};

class Point2d
{
public:
    constexpr Point2d(const int x, const int y)
        : m_X(x),
          m_Y(y)
    {
    }

    constexpr int GetX() const { return m_X; }
    constexpr int GetY() const { return m_Y; }

    constexpr friend bool operator==(const Point2d& a, const Point2d& b) noexcept
    {
        return a.m_X == b.m_X && a.m_Y == b.m_Y;
    }

private:
    int m_X{ 0 }, m_Y{ 0 };
};

class Rect
{
public:
    Rect() = delete;

    struct RectParams
    {
        int X, Y;
        unsigned Width, Height;
    };

    explicit Rect(const RectParams& params) noexcept;

    Rect(const Point2d& p0, const Point2d& p1) noexcept
        : Rect(MakeRectParams(p0, p1))
    {
    }

    explicit Rect(const Dimension2d& dim) noexcept
        : Rect(RectParams{ .X = 0, .Y = 0, .Width = dim.GetWidth(), .Height = dim.GetHeight() })
    {
    }

    int GetX() const { return m_X; }
    int GetY() const { return m_Y; }
    unsigned GetWidth() const { return m_Width; }
    unsigned GetHeight() const { return m_Height; }
    int GetRight() const { return m_X + static_cast<int>(m_Width); }
    int GetBottom() const { return m_Y + static_cast<int>(m_Height); }

    constexpr Dimension2d GetDimensions() const { return Dimension2d(m_Width, m_Height); }

    constexpr float GetAspectRatio() const { return GetDimensions().GetAspectRatio(); }

    bool Contains(const Point2d& point) const noexcept;

    bool Contains(const Rect& other) const noexcept;

    bool Intersects(const Rect& other) const noexcept;

    Rect Intersect(const Rect& other) const noexcept;

    constexpr friend bool operator==(const Rect& a, const Rect& b) noexcept
    {
        return a.m_X == b.m_X
            && a.m_Y == b.m_Y
            && a.m_Width == b.m_Width
            && a.m_Height == b.m_Height;
    }

private:
    static constexpr RectParams MakeRectParams(const Point2d& p0, const Point2d& p1) noexcept
    {
        const int x = std::min(p0.GetX(), p1.GetX());
        const int y = std::min(p0.GetY(), p1.GetY());
        const int right = std::max(p0.GetX(), p1.GetX());
        const int bottom = std::max(p0.GetY(), p1.GetY());

        const unsigned width = static_cast<unsigned>(right) - static_cast<unsigned>(x);
        const unsigned height = static_cast<unsigned>(bottom) - static_cast<unsigned>(y);

#ifndef NDEBUG
        constexpr unsigned kMaxDimension = static_cast<unsigned>(std::numeric_limits<int>::max());
#endif

        MLG_ASSERT(width <= kMaxDimension, "Width exceeds the int range");
        MLG_ASSERT(height <= kMaxDimension, "Height exceeds the int range");

        return RectParams{ .X = x, .Y = y, .Width = width, .Height = height };
    }

    int m_X{ 0 }, m_Y{ 0 };
    unsigned m_Width{ 0 }, m_Height{ 0 };
};

using Radiansf = Radians<float>;
using UnitQuatf = UnitQuat<float>;
using TrTransformf = TrTransform<float>;
using TrsTransformf = TrsTransform<float>;

#include <span>
struct VVec3
{
    std::span<float> X;
    std::span<float> Y;
    std::span<float> Z;
};