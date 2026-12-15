#include <gtest/gtest.h>

#include <cmath>

#include "BoundingVolumes.h"

// NOLINTBEGIN(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)

namespace
{
constexpr float EPS = 1e-6f;

void ExpectVec3Eq(const glm::vec3& actual, const glm::vec3& expected)
{
    EXPECT_FLOAT_EQ(actual.x, expected.x);
    EXPECT_FLOAT_EQ(actual.y, expected.y);
    EXPECT_FLOAT_EQ(actual.z, expected.z);
}
} // namespace

TEST(BoundingSphere, Constructor_StoresCenterAndRadius)
{
    const BoundingSphere sphere(glm::vec3(1.0f, -2.0f, 3.0f), 2.5f);

    ExpectVec3Eq(sphere.GetCenter(), glm::vec3(1.0f, -2.0f, 3.0f));
    EXPECT_FLOAT_EQ(sphere.GetRadius(), 2.5f);
}

TEST(BoundingSphere, Constructor_FromBoundingBox)
{
    const BoundingBox box(glm::vec3(-1.0f, -2.0f, -3.0f), glm::vec3(3.0f, 2.0f, 1.0f));

    const BoundingSphere sphere(box);

    ExpectVec3Eq(sphere.GetCenter(), glm::vec3(1.0f, 0.0f, -1.0f));
    EXPECT_NEAR(sphere.GetRadius(), std::sqrt(12.0f), EPS);
}

TEST(BoundingSphere, MergeOperator_WhenContainingSphere_ReturnsContaining)
{
    const BoundingSphere a(glm::vec3(0.0f, 0.0f, 0.0f), 10.0f);
    const BoundingSphere b(glm::vec3(1.0f, 0.0f, 0.0f), 2.0f);

    const BoundingSphere merged = a + b;

    ExpectVec3Eq(merged.GetCenter(), a.GetCenter());
    EXPECT_FLOAT_EQ(merged.GetRadius(), a.GetRadius());
}

TEST(BoundingSphere, MergeOperator_WhenDisjoint_ComputesEnclosingSphere)
{
    const BoundingSphere a(glm::vec3(0.0f, 0.0f, 0.0f), 1.0f);
    const BoundingSphere b(glm::vec3(4.0f, 0.0f, 0.0f), 1.0f);

    const BoundingSphere merged = a + b;

    ExpectVec3Eq(merged.GetCenter(), glm::vec3(2.0f, 0.0f, 0.0f));
    EXPECT_FLOAT_EQ(merged.GetRadius(), 3.0f);
}

TEST(BoundingSphere, CompoundMerge_AssignsMergedSphere)
{
    BoundingSphere a(glm::vec3(0.0f, 0.0f, 0.0f), 2.0f);
    const BoundingSphere b(glm::vec3(3.0f, 0.0f, 0.0f), 2.0f);

    a += b;

    ExpectVec3Eq(a.GetCenter(), glm::vec3(1.5f, 0.0f, 0.0f));
    EXPECT_FLOAT_EQ(a.GetRadius(), 3.5f);
}

TEST(BoundingSphere, MultiplyByMat44_TransformsCenterAndKeepsRadius)
{
    const BoundingSphere sphere(glm::vec3(1.0f, 2.0f, 3.0f), 2.5f);
    // Use TrsTransform to compose 37° rotation about X, Y, Z axes with scale and translation
    const Radiansf angle(37.0f * std::numbers::pi_v<float> / 180.0f);
    const UnitQuatf Qx(angle, glm::vec3{1,0,0});
    const UnitQuatf Qy(angle, glm::vec3{0,1,0});
    const UnitQuatf Qz(angle, glm::vec3{0,0,1});
    
    TrsTransformf trs;
    trs.R = Qz * Qy * Qx;  // Compose rotations: apply Rx, then Ry, then Rz
    trs.S = glm::vec3(1.0f, 1.0f, 1.0f);
    trs.T = glm::vec3(4.0f, -5.0f, 6.0f);
    const glm::mat4x4 transform = trs.ToMatrix();

    const BoundingSphere transformed = transform * sphere;

    EXPECT_NEAR(transformed.GetCenter().x, 6.49315f, 1e-4f);
    EXPECT_NEAR(transformed.GetCenter().y, -3.38194f, 1e-4f);
    EXPECT_NEAR(transformed.GetCenter().z, 8.27290f, 1e-4f);
    EXPECT_FLOAT_EQ(transformed.GetRadius(), sphere.GetRadius());
}

// NOLINTEND(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)
