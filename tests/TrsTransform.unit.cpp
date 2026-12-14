#include <gtest/gtest.h>

#include <numbers>

#include "VecMath.h"

// NOLINTBEGIN(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)

namespace
{
constexpr float EPS = 1e-5f;

void
ExpectVec3Near(const glm::vec3& actual, const glm::vec3& expected, float eps = EPS)
{
    EXPECT_NEAR(actual.x, expected.x, eps);
    EXPECT_NEAR(actual.y, expected.y, eps);
    EXPECT_NEAR(actual.z, expected.z, eps);
}

void
ExpectVec4Near(const glm::vec4& actual, const glm::vec4& expected, float eps = EPS)
{
    EXPECT_NEAR(actual.x, expected.x, eps);
    EXPECT_NEAR(actual.y, expected.y, eps);
    EXPECT_NEAR(actual.z, expected.z, eps);
    EXPECT_NEAR(actual.w, expected.w, eps);
}

void
ExpectMat44Near(const Mat44f& actual, const Mat44f& expected, float eps = EPS)
{
    for(size_t row = 0; row < 4; ++row)
    {
        for(glm::vec4::length_type col = 0; col < 4; ++col)
        {
            EXPECT_NEAR(actual[row][col], expected[row][col], eps);
        }
    }
}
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
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{0,0,1});
    trs.S = glm::vec3(2.0f, 3.0f, 4.0f);

    const Mat44f m = trs.ToMatrix();

    ExpectVec4Near(m * glm::vec3(1.0f, 0.0f, 0.0f), glm::vec4(10.0f, 0.0f, 5.0f, 1.0f));
    ExpectVec4Near(m * glm::vec3(0.0f, 1.0f, 0.0f), glm::vec4(7.0f, -2.0f, 5.0f, 1.0f));
    ExpectVec4Near(m * glm::vec3(0.0f, 0.0f, 1.0f), glm::vec4(10.0f, -2.0f, 9.0f, 1.0f));
}

TEST(TrsTransformf, MultiplyOperator_Vec3_MatchesMatrixTransform)
{
    TrsTransformf trs;
    trs.T = glm::vec3(4.0f, -1.0f, 2.0f);
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{0,0,1});
    trs.S = glm::vec3(2.0f, 3.0f, 4.0f);

    const glm::vec3 point(1.0f, 2.0f, -1.0f);
    const glm::vec3 transformed = trs * point;

    const glm::vec4 expected4 = trs.ToMatrix() * point;
    ExpectVec3Near(transformed, glm::vec3(expected4));
}

TEST(TrsTransformf, FromMatrix_RoundTrip)
{
    TrsTransformf source;
    source.T = glm::vec3(-7.0f, 8.0f, 1.5f);
    source.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 5.0f), glm::vec3{0,1,0});
    source.S = glm::vec3(1.25f, 2.5f, 0.75f);

    const Mat44f matrix = source.ToMatrix();

    const TrsTransformf reconstructed = TrsTransformf::FromMatrix(matrix);
    const Mat44f rebuilt = reconstructed.ToMatrix();

    ExpectMat44Near(rebuilt, matrix, 1e-4f);
}

TEST(TrsTransformf, LocalAxes_FollowRotation)
{
    TrsTransformf trs;
    trs.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 2.0f), glm::vec3{0,0,1});

    const glm::vec3 xAxis = trs.LocalXAxis();
    const glm::vec3 yAxis = trs.LocalYAxis();
    const glm::vec3 zAxis = trs.LocalZAxis();

    ExpectVec3Near(xAxis, glm::vec3(0.0f, 1.0f, 0.0f));
    ExpectVec3Near(yAxis, glm::vec3(-1.0f, 0.0f, 0.0f));
    ExpectVec3Near(zAxis, glm::vec3(0.0f, 0.0f, 1.0f));

    EXPECT_NEAR(glm::length(xAxis), 1.0f, EPS);
    EXPECT_NEAR(glm::length(yAxis), 1.0f, EPS);
    EXPECT_NEAR(glm::length(zAxis), 1.0f, EPS);
}

TEST(TrsTransformf, Equality)
{
    TrsTransformf a;
    a.T = glm::vec3(1.0f, 2.0f, 3.0f);
    a.R = UnitQuatf(Radiansf(std::numbers::pi_v<float> / 4.0f), glm::vec3{1,0,0});
    a.S = glm::vec3(2.0f, 2.0f, 2.0f);

    const TrsTransformf b = a;
    TrsTransformf c = a;
    c.T.z += 1.0f;

    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a == c);
}

// NOLINTEND(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)
