#include "BoundingVolumes.h"

#include <gtest/gtest.h>

// NOLINTBEGIN(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)

namespace
{
void
ExpectVec3Eq(const glm::vec3& actual, const glm::vec3& expected)
{
    EXPECT_FLOAT_EQ(actual.x, expected.x);
    EXPECT_FLOAT_EQ(actual.y, expected.y);
    EXPECT_FLOAT_EQ(actual.z, expected.z);
}
} // namespace

TEST(BoundingBox, Constructor_ComputesCenterAndHalfExtents)
{
    const BoundingBox box(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(4.0f, 2.0f, 6.0f));

    ExpectVec3Eq(box.GetCenter(), glm::vec3(2.0f, 1.0f, 3.0f));
    ExpectVec3Eq(box.GetHalfExtents(), glm::vec3(2.0f, 1.0f, 3.0f));
}

TEST(BoundingBox, Constructor_WithUnorderedPointsStillProducesPositiveHalfExtents)
{
    const BoundingBox box(glm::vec3(4.0f, 2.0f, 6.0f), glm::vec3(0.0f, 0.0f, 0.0f));

    ExpectVec3Eq(box.GetCenter(), glm::vec3(2.0f, 1.0f, 3.0f));
    ExpectVec3Eq(box.GetHalfExtents(), glm::vec3(2.0f, 1.0f, 3.0f));
}

TEST(BoundingBox, MergeOperator_EnclosesBothBoxes)
{
    const BoundingBox a(glm::vec3(-2.0f, -1.0f, -3.0f), glm::vec3(2.0f, 1.0f, 3.0f));
    const BoundingBox b(glm::vec3(1.0f, -5.0f, -1.0f), glm::vec3(8.0f, 4.0f, 10.0f));

    const BoundingBox merged = a + b;

    ExpectVec3Eq(merged.GetCenter(), glm::vec3(3.0f, -0.5f, 3.5f));
    ExpectVec3Eq(merged.GetHalfExtents(), glm::vec3(5.0f, 4.5f, 6.5f));
}

TEST(BoundingBox, CompoundMerge_AssignsMergedBounds)
{
    BoundingBox a(glm::vec3(-2.0f, -2.0f, -2.0f), glm::vec3(0.0f, 0.0f, 0.0f));
    const BoundingBox b(glm::vec3(-1.0f, -1.0f, -1.0f), glm::vec3(3.0f, 5.0f, 7.0f));

    a += b;

    ExpectVec3Eq(a.GetCenter(), glm::vec3(0.5f, 1.5f, 2.5f));
    ExpectVec3Eq(a.GetHalfExtents(), glm::vec3(2.5f, 3.5f, 4.5f));
}

TEST(BoundingBox, MultiplyByMat44_TransformsCenterAndKeepsHalfExtents)
{
    const BoundingBox box(glm::vec3(0.0f, 2.0f, 4.0f), glm::vec3(2.0f, 6.0f, 10.0f));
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

    const BoundingBox transformed = transform * box;

    EXPECT_NEAR(transformed.GetCenter().x, 9.09451f, 1e-4f);
    EXPECT_NEAR(transformed.GetCenter().y, -2.43589f, 1e-4f);
    EXPECT_NEAR(transformed.GetCenter().z, 11.78544f, 1e-4f);
    ExpectVec3Eq(transformed.GetHalfExtents(), box.GetHalfExtents());
}

TEST(BoundingBox, FromVertices_UsesProvidedIndices)
{
    const Vertex vertices[] //
        {
            { .pos = glm::vec3(-1.0f, 2.0f, 3.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 0.0f, .v = 0.0f } } },
            { .pos = glm::vec3(4.0f, -2.0f, 5.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 1.0f, .v = 0.0f } } },
            { .pos = glm::vec3(10.0f, 10.0f, 10.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 1.0f, .v = 1.0f } } },
            { .pos = glm::vec3(0.0f, 8.0f, -1.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 0.0f, .v = 1.0f } } },
        };

    const VertexIndex indices[] = { 0, 1, 3 };

    const BoundingBox box = BoundingBox::FromVertices(vertices, indices);

    ExpectVec3Eq(box.GetCenter(), glm::vec3(1.5f, 3.0f, 2.0f));
    ExpectVec3Eq(box.GetHalfExtents(), glm::vec3(2.5f, 5.0f, 3.0f));
}

TEST(BoundingBox, FromVertices_SingleIndexProducesDegenerateBox)
{
    const Vertex vertices[] //
        {
            { .pos = glm::vec3(-3.5f, 1.25f, 9.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 0.0f, .v = 0.0f } } },
            { .pos = glm::vec3(0.0f, 0.0f, 0.0f),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .uvs = { { .u = 1.0f, .v = 1.0f } } },
        };

    const VertexIndex indices[] = { 0 };

    const BoundingBox box = BoundingBox::FromVertices(vertices, indices);

    ExpectVec3Eq(box.GetCenter(), glm::vec3(-3.5f, 1.25f, 9.0f));
    ExpectVec3Eq(box.GetHalfExtents(), glm::vec3(0.0f, 0.0f, 0.0f));
}

// NOLINTEND(readability-magic-numbers,cppcoreguidelines-avoid-magic-numbers)
