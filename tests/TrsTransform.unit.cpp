#include "VecMath.h"

#include <gtest/gtest.h>
#include <limits>
#include <numbers>
#include <SDL3/SDL_assert.h>

// NOLINTBEGIN(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)

namespace
{
constexpr float EPS = 1e-5f;

void
ExpectVec3Near(const glm::vec3& actual, const glm::vec3& expected, float eps)
{
    EXPECT_NEAR(actual.x, expected.x, eps);
    EXPECT_NEAR(actual.y, expected.y, eps);
    EXPECT_NEAR(actual.z, expected.z, eps);
}

void
ExpectVec4Near(const glm::vec4& actual, const glm::vec4& expected, float eps)
{
    EXPECT_NEAR(actual.x, expected.x, eps);
    EXPECT_NEAR(actual.y, expected.y, eps);
    EXPECT_NEAR(actual.z, expected.z, eps);
    EXPECT_NEAR(actual.w, expected.w, eps);
}

void
ExpectMat44Near(const glm::mat4x4& actual, const glm::mat4x4& expected, float eps)
{
    for(glm::vec4::length_type row = 0; row < 4; ++row)
    {
        for(glm::vec4::length_type col = 0; col < 4; ++col)
        {
            EXPECT_NEAR(actual[row][col], expected[row][col], eps);
        }
    }
}

/// Lets failure-path tests check the Result after MLG_CHECK reports an assertion.
class IgnoreTrsAssertions final
{
public:
    IgnoreTrsAssertions()
        : m_PreviousHandler(SDL_GetAssertionHandler(&m_PreviousUserData))
    {
        SDL_SetAssertionHandler(&Ignore, nullptr);
    }

    ~IgnoreTrsAssertions() { SDL_SetAssertionHandler(m_PreviousHandler, m_PreviousUserData); }

    IgnoreTrsAssertions(const IgnoreTrsAssertions&) = delete;
    IgnoreTrsAssertions& operator=(const IgnoreTrsAssertions&) = delete;
    IgnoreTrsAssertions(IgnoreTrsAssertions&&) = delete;
    IgnoreTrsAssertions& operator=(IgnoreTrsAssertions&&) = delete;

private:
    static SDL_AssertState SDLCALL Ignore(const SDL_AssertData*, void*)
    {
        return SDL_ASSERTION_IGNORE;
    }

    void* m_PreviousUserData{ nullptr };
    SDL_AssertionHandler m_PreviousHandler{ nullptr };
};
} // namespace

TEST(TrsTransformf, DefaultConstruction)
{
    const TrsTransformf trs{};

    EXPECT_EQ(trs.T, glm::vec3(0.0f));
    EXPECT_EQ(trs.S, glm::vec3(1.0f));
    EXPECT_EQ(trs.R, UnitQuatf(0.0f, 0.0f, 0.0f, 1.0f));
}

TEST(TrsTransformf, ToMatrix_AppliesScaleRotationTranslation)
{
    TrsTransformf trs;
    trs.T = glm::vec3(10.0f, -2.0f, 5.0f);
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{ 0, 0, 1 });
    trs.S = glm::vec3(2.0f, 3.0f, 4.0f);

    const glm::mat4x4 m = trs.ToMatrix();

    ExpectVec4Near(m * glm::vec4(1.0f, 0.0f, 0.0f, 1.0f), glm::vec4(10.0f, 0.0f, 5.0f, 1.0f), EPS);
    ExpectVec4Near(m * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), glm::vec4(7.0f, -2.0f, 5.0f, 1.0f), EPS);
    ExpectVec4Near(m * glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), glm::vec4(10.0f, -2.0f, 9.0f, 1.0f), EPS);
}

TEST(TrsTransformf, MultiplyOperator_Vec3_MatchesMatrixTransform)
{
    TrsTransformf trs;
    trs.T = glm::vec3(4.0f, -1.0f, 2.0f);
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{ 0, 0, 1 });
    trs.S = glm::vec3(2.0f, 3.0f, 4.0f);

    const glm::vec3 point(1.0f, 2.0f, -1.0f);
    const glm::vec3 transformed = trs * point;

    const glm::vec4 expected4 = trs.ToMatrix() * glm::vec4{ point, 1 };
    ExpectVec3Near(transformed, glm::vec3(expected4), EPS);
}

TEST(TrsTransformf, FromMatrix_RoundTrip)
{
    TrsTransformf source;
    source.T = glm::vec3(-7.0f, 8.0f, 1.5f);
    source.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 5.0f), glm::vec3{ 0, 1, 0 });
    source.S = glm::vec3(1.25f, 2.5f, 0.75f);

    const glm::mat4x4 matrix = source.ToMatrix();

    const auto reconstructed = TrsTransformf::FromMatrix(matrix);
    ASSERT_TRUE(reconstructed);
    const glm::mat4x4 rebuilt = reconstructed.Value().ToMatrix();

    ExpectMat44Near(rebuilt, matrix, 1e-4f);
}

TEST(TrsTransformf, FromMatrix_SmallScaleRoundTrip)
{
    const glm::vec3 scales[] = {
        glm::vec3(0.001f),
        glm::vec3(0.0001f, 0.002f, 0.003f),
    };

    for(const glm::vec3& scale : scales)
    {
        SCOPED_TRACE(scale.x);
        TrsTransformf source;
        source.T = glm::vec3(-7.0f, 8.0f, 1.5f);
        source.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 5.0f), glm::vec3{ 0, 1, 0 });
        source.S = scale;
        const glm::mat4x4 matrix = source.ToMatrix();

        const auto reconstructed = TrsTransformf::FromMatrix(matrix);
        ASSERT_TRUE(reconstructed);
        ExpectVec3Near(reconstructed->T, source.T, EPS);
        ExpectVec3Near(reconstructed->S, source.S, 1e-8f);
        ExpectMat44Near(reconstructed->ToMatrix(), matrix, 1e-8f);
    }
}

TEST(TrsTransformf, FromMatrix_NegativeScaleRoundTrip)
{
    // Decomposition may assign signs to different axes. Compare the rebuilt matrix.
    for(unsigned signs = 1; signs < 8; ++signs)
    {
        SCOPED_TRACE(signs);
        TrsTransformf source;
        source.T = glm::vec3(-7.0f, 8.0f, 1.5f);
        source.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 5.0f), glm::vec3{ 0, 1, 0 });
        source.S = glm::vec3((signs & 1) ? -1.25f : 1.25f,
            (signs & 2) ? -2.5f : 2.5f,
            (signs & 4) ? -0.75f : 0.75f);
        const glm::mat4x4 matrix = source.ToMatrix();

        const auto reconstructed = TrsTransformf::FromMatrix(matrix);
        ASSERT_TRUE(reconstructed);
        ExpectMat44Near(reconstructed->ToMatrix(), matrix, 1e-5f);
    }
}

TEST(TrsTransformf, FromMatrix_RejectsZeroScale)
{
    const IgnoreTrsAssertions ignoreAssertions;

    for(glm::vec3::length_type axis = 0; axis < 3; ++axis)
    {
        SCOPED_TRACE(axis);
        glm::mat4x4 matrix(1.0f);
        matrix[axis][axis] = 0.0f;
        EXPECT_FALSE(TrsTransformf::FromMatrix(matrix));
    }
}

TEST(TrsTransformf, FromMatrix_RejectsNonFiniteBasisLengths)
{
    const IgnoreTrsAssertions ignoreAssertions;

    const float invalidScales[] = {
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN(),
        // Finite input can overflow when glm::length squares the components.
        std::numeric_limits<float>::max(),
    };

    for(const float scale : invalidScales)
    {
        SCOPED_TRACE(scale);
        for(glm::vec3::length_type axis = 0; axis < 3; ++axis)
        {
            SCOPED_TRACE(axis);
            glm::mat4x4 matrix(1.0f);
            matrix[axis][axis] = scale;
            EXPECT_FALSE(TrsTransformf::FromMatrix(matrix));
        }
    }
}

TEST(TrsTransformf, LocalAxes_FollowRotation)
{
    TrsTransformf trs;
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{ 0, 0, 1 });

    const glm::vec3 xAxis = trs.LocalXAxis();
    const glm::vec3 yAxis = trs.LocalYAxis();
    const glm::vec3 zAxis = trs.LocalZAxis();

    ExpectVec3Near(xAxis, glm::vec3(0.0f, 1.0f, 0.0f), EPS);
    ExpectVec3Near(yAxis, glm::vec3(-1.0f, 0.0f, 0.0f), EPS);
    ExpectVec3Near(zAxis, glm::vec3(0.0f, 0.0f, 1.0f), EPS);

    EXPECT_NEAR(glm::length(xAxis), 1.0f, EPS);
    EXPECT_NEAR(glm::length(yAxis), 1.0f, EPS);
    EXPECT_NEAR(glm::length(zAxis), 1.0f, EPS);
}

TEST(TrsTransformf, Equality)
{
    TrsTransformf a;
    a.T = glm::vec3(1.0f, 2.0f, 3.0f);
    a.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 4.0f), glm::vec3{ 1, 0, 0 });
    a.S = glm::vec3(2.0f, 2.0f, 2.0f);

    const TrsTransformf b = a;
    TrsTransformf c = a;
    c.T.z += 1.0f;

    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a == c);
}

// NOLINTEND(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)
