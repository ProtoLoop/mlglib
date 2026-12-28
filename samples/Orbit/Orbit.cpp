#include "CameraActor.h"
#include "CommonActionIds.h"
#include "DevUi.h"
#include "GpuHelper.h"
#include "IGame.h"
#include "ImGuiRenderer.h"
#include "Level.h"
#include "PerfMetrics.h"
#include "ResourceBundle.h"
#include "Scene.h"
#include "SceneTypes.h"
#include "ShapeDefs.h"
#include "System.h"
#include "ThreadPool.h"
#include "View.h"

#include <arm_neon.h>
#include <imgui.h>
#include <random>
#include <ranges>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <vector>

namespace
{
constexpr const char* kGameName = "Orbit";

constexpr float kPhysicsFps = 120.0f;
constexpr float kPhysicsTimeStep = 1.0f / kPhysicsFps;
constexpr float kGravitationalConstant = 0.1f; // 6.674e-11f;//(m^3 kg^-1 s^-2)

constexpr bool kApplyGravityMultithreaded = true;

constexpr ActionIdentifier Explode("Explode");
constexpr ActionIdentifier StopAll("StopAll");
constexpr ActionIdentifier Pause("Pause");

struct PerfCounterGlobals
{
    static inline PerfCounter TotalPE{ { .Name = "Energy.PE" } }; // Potential Energy
    static inline PerfCounter TotalKE{ { .Name = "Energy.KE" } }; // Kinetic Energy
    static inline PerfCounter TotalEnergy{ { .Name = "Energy.Total" } };
};

SceneDef
CreateSceneDef()
{
    [[maybe_unused]] constexpr float kBallRadius = 1.0f;
    [[maybe_unused]] constexpr float kBoxExtent = kBallRadius * 2;
    [[maybe_unused]] constexpr float kTorusRingRadius = 2.0f;
    [[maybe_unused]] constexpr float kTorusTubeRadius = 1.0f;
    [[maybe_unused]] constexpr float kTorusSmoothness = 1.0f;

    constexpr float kDispersionRadius = 20;
    constexpr float kMaxBodyRadius = 1.0f;
    constexpr float kMinBodyRadius = 0.1f;
    constexpr size_t kNumModels = 10;

    // Fixed seed for reproducibility
    constexpr unsigned kRngSeed = 12345;
    std::mt19937 gen(kRngSeed);
    std::uniform_real_distribution<float> disF(-1, 1);
    std::uniform_int_distribution<size_t> disI(0, kNumModels - 1);

    // Create models of varying sizes.
    struct Model
    {
        float Radius{};
        ModelDef Def;
    };

    Model models[kNumModels];
    float modelRadius = kMinBodyRadius;
    for(size_t i = 0; i < kNumModels;
        ++i, modelRadius += (kMaxBodyRadius - kMinBodyRadius) / kNumModels)
    {
        models[i] = Model //
            { .Radius = modelRadius,
                .Def = {
                    .Name{ SceneDefs::NameType::Format("Shape{}", i) },
                    .MeshDefs //
                    {
                        ShapeDefs::Ball({ .Radius = modelRadius }),
                    },
                } };
    }

#ifndef NDEBUG
    // Reduce the number of bodies in debug builds to improve performance.
    constexpr size_t kNumBodies = 500;
#else
    constexpr size_t kNumBodies = 1000;
#endif

    const MeshDef torus = ShapeDefs::Torus({ .RingRadius = kTorusRingRadius,
        .TubeRadius = kTorusTubeRadius,
        .Smoothness = kTorusSmoothness });

    std::vector<RootNodeDef> nodeDefs;
    nodeDefs.reserve(kNumBodies);

    for(size_t i = 0; i < kNumBodies; ++i)
    {
        // Select a random model.
        const size_t modelIndex = disI(gen);
        const Model& model = models[modelIndex];

        const float radius = model.Radius;
        const float mass = radius;
        const glm::vec3 position //
            {
                disF(gen) * kDispersionRadius,
                disF(gen) * kDispersionRadius,
                disF(gen) * kDispersionRadius,
            };

        RootNodeDef nodeDef //
            {
                .Name{ SceneDefs::NameType::Format("Body{}", i) },
                .Transform{ .T{ position } },
                .Model = ModelRef{ .Name{ model.Def.Name } },
                .Body =
                    RigidBodyDef //
                {
                    .Mass{ mass },
                    .MotionType = MotionType::Dynamic,
                    .Colliders =
                    {
                        ColliderDef //
                        {
                            .Shape =
                                SphereDef //
                            {
                                .Center = glm::vec3(0),
                                .Radius = radius,
                            },
                            /*BoxDef //
                            {
                                .Center = glm::vec3(0),
                                .HalfExtents = glm::vec3(radius),
                            },*/
                            .CollisionType = CollisionType::Block,
                        },
                    },
                },
            };

        nodeDefs.push_back(std::move(nodeDef));
    }

    std::vector<ModelDef> modelDefs;
    modelDefs.reserve(kNumModels);
    for(const Model& model : models)
    {
        modelDefs.push_back(model.Def);
    }

    return SceneDef //
        {
            .ModelDefs = std::move(modelDefs),
            .NodeDefs = std::move(nodeDefs),
        };
}

/// Applies random linear velocities to all bodies in the physics scene.
void
ApplyRandomVelocities(Scene& scene)
{
    constexpr float kMaxSpeed = 0.5f; // 2.0f;
    constexpr float kMinSpeed = 0.1f; // 1.0f;
    constexpr unsigned kRngSeed = 12345;

    std::mt19937 gen(kRngSeed);
    std::uniform_real_distribution<float> dis(-1, 1);

    for(PhysicsNode& node : scene.GetAllPhysicsNodes())
    {
        const glm::vec3 randomNormal = glm::normalize(glm::vec3{ dis(gen), dis(gen), dis(gen) });
        const glm::vec3 randomVel =
            randomNormal * (kMinSpeed + (std::abs(dis(gen)) * (kMaxSpeed - kMinSpeed)));

        node.SetLinearVelocity(randomVel);
    }
}

struct ApplyGravityBatchParams
{
    size_t StartIndexA{ 0 };
    size_t StartIndexB{ 0 };
    size_t BatchSize{ 0 };

    std::span<const float> BodyX;
    std::span<const float> BodyY;
    std::span<const float> BodyZ;
    std::span<const float> InvMasses;

    std::span<float> ForceX;
    std::span<float> ForceY;
    std::span<float> ForceZ;

    double PotentialEnergyy{ 0 };

    std::atomic<size_t>* FinishCounter{ nullptr };
};

void
ApplyGravityRow(
    ApplyGravityBatchParams* batchParams, const size_t i, const size_t jStart, const size_t jEnd)
{
    // Minimum distance to avoid singularities in gravitational force calculations.
    constexpr float kMinDistance = 0.1f;
    constexpr float kMinDistance2 = kMinDistance * kMinDistance;

    const float ax = batchParams->BodyX[i];
    const float ay = batchParams->BodyY[i];
    const float az = batchParams->BodyZ[i];
    const float am = 1.0f / batchParams->InvMasses[i];

    const float* __restrict centerx = batchParams->BodyX.data();
    const float* __restrict centery = batchParams->BodyY.data();
    const float* __restrict centerz = batchParams->BodyZ.data();
    const float* __restrict invMasses = batchParams->InvMasses.data();

    float* __restrict fx = batchParams->ForceX.data();
    float* __restrict fy = batchParams->ForceY.data();
    float* __restrict fz = batchParams->ForceZ.data();

    float forceAX = 0, forceAY = 0, forceAZ = 0;
    double energy = 0;

    MLG_ASSERT(jStart < batchParams->BodyX.size(), "StartIndexB must be greater than StartIndexA");

    // VECTORIZE
    //  NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    for(size_t j = jStart; j < jEnd; ++j)
    {
        const float dx = centerx[j] - ax;
        const float dy = centery[j] - ay;
        const float dz = centerz[j] - az;

        const float delta2 = (dx * dx) + (dy * dy) + (dz * dz);
        const float r2 = std::max(delta2, kMinDistance2);

        const float massProduct = am * (1.0f / invMasses[j]);
        const float invR = 1.0f / std::sqrt(r2);

        // F = G * (m1 * m2) / r^2
        // PE = -G * (m1 * m2) / r
        // PE = -F * r

        // Force magnitude at clamped distance.
        // Not actual distance if the bodies are closer than the sum of their radii, but this is a
        // common technique to avoid singularities in gravitational simulations.
        const float A = kGravitationalConstant * massProduct;
        const float F = A * invR * invR;
        const float PE = -A * invR;

        // Multiply the force magnitude by the normalized direction vector between centers.
        // Outside the min distance the length of the direction vector is 1.
        // Inside the min distance the length of the direction vector is r/R,
        // where r is the distance between centers and R is the sum of the radii.
        // This provides a softening effect as distance between centers approaches zero,
        // preventing singularities and extreme accelerations.
        const float forceX = F * dx * invR;
        const float forceY = F * dy * invR;
        const float forceZ = F * dz * invR;

        forceAX += forceX;
        forceAY += forceY;
        forceAZ += forceZ;

        // Inside the minimum distance, the actual force magnitude is A*r/R^3.
        // Since F = -dU/dr, integrating gives U = A*r^2/(2*R^3) + C.
        // Choosing C so this meets the ordinary potential, U(R) = -A/R, gives
        // U = A*r^2/(2*R^3) - 3*A/(2*R). The expression below combines that
        // softened potential with PE = -A/r outside the minimum distance.
        const float pe = PE - (0.5f * A * invR * (1.0f - (delta2 / r2)));
        energy += pe;

        fx[j] -= forceX;
        fy[j] -= forceY;
        fz[j] -= forceZ;
    }

    fx[i] += forceAX;
    fy[i] += forceAY;
    fz[i] += forceAZ;

    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    batchParams->PotentialEnergyy += energy;
}

void
ApplyGravityBatch(ApplyGravityBatchParams* batchParams)
{
    batchParams->PotentialEnergyy = 0;

    size_t count = 0;

    size_t j = batchParams->StartIndexB;

    for(size_t i = batchParams->StartIndexA;
        i < batchParams->BodyX.size() && count < batchParams->BatchSize;
        ++i, j = i + 1)
    {
        const size_t jStart = j;
        const size_t jEnd =
            std::min(batchParams->BodyX.size(), jStart + (batchParams->BatchSize - count));
        ApplyGravityRow(batchParams, i, jStart, jEnd);

        count += (jEnd - jStart);
    }

    batchParams->FinishCounter->fetch_add(1, std::memory_order_release);
    batchParams->FinishCounter->notify_all();
}

// Returns the total potential energy of the system after applying gravity.
void
ApplyGravity(Scene& scene, ThreadPool& threadPool)
{
    MLG_SCOPED_TIMER("Physics.ApplyGravity");

    const std::span physNodes = scene.GetAllPhysicsNodes();

    const size_t numPairs = physNodes.size() * (physNodes.size() - 1) / 2;
    const size_t workerCount = threadPool.GetWorkerCount();
    const size_t batchSize = (numPairs / workerCount) + (numPairs % workerCount != 0 ? 1 : 0);
    const size_t numBatches = (numPairs / batchSize) + (numPairs % batchSize != 0 ? 1 : 0);

    std::vector<std::vector<float>> forceX(numBatches, std::vector<float>(physNodes.size(), 0));
    std::vector<std::vector<float>> forceY(numBatches, std::vector<float>(physNodes.size(), 0));
    std::vector<std::vector<float>> forceZ(numBatches, std::vector<float>(physNodes.size(), 0));

    std::vector<float> posArrays[3] //
        {
            std::vector<float>(physNodes.size()),
            std::vector<float>(physNodes.size()),
            std::vector<float>(physNodes.size()),
        };

    std::vector<float> invMassesArray(physNodes.size());

    const VVec3 positions{ .X = posArrays[0], .Y = posArrays[1], .Z = posArrays[2] };
    const std::span invMasses(invMassesArray);

    for(size_t i = 0; i < physNodes.size(); ++i)
    {
        const PhysicsNode& node = physNodes[i];
        const glm::vec3 lv = node.GetPosition();
        positions.X[i] = lv.x;
        positions.Y[i] = lv.y;
        positions.Z[i] = lv.z;
        invMasses[i] = node.GetInverseMass();
    }

    size_t pairCount = 0;

    std::atomic<size_t> finishCounter;
    std::vector<ApplyGravityBatchParams> batches;
    batches.reserve(numBatches);

    size_t startIndexA = 0, startIndexB = 1;

    for(size_t i = 0; i < physNodes.size(); ++i)
    {
        if(invMasses[i] == 0)
        {
            // Skip infinite mass bodies
            continue;
        }

        for(size_t j = i + 1; j < physNodes.size(); ++j, ++pairCount)
        {
            if(invMasses[j] == 0)
            {
                // Skip infinite mass bodies
                continue;
            }

            if(pairCount >= batchSize)
            {
                const ApplyGravityBatchParams batchParams //
                    {
                        .StartIndexA = startIndexA,
                        .StartIndexB = startIndexB,
                        .BatchSize = pairCount,
                        .BodyX = positions.X,
                        .BodyY = positions.Y,
                        .BodyZ = positions.Z,
                        .InvMasses = invMasses,
                        .ForceX = forceX[batches.size()],
                        .ForceY = forceY[batches.size()],
                        .ForceZ = forceZ[batches.size()],
                        .FinishCounter = &finishCounter,
                    };

                ApplyGravityBatchParams& params = batches.emplace_back(batchParams);

                if constexpr(kApplyGravityMultithreaded)
                {
                    threadPool.Enqueue<ApplyGravityBatch>(&params);
                }
                else
                {
                    ApplyGravityBatch(&params);
                }

                pairCount = 0;
                startIndexA = i;
                startIndexB = j;
            }
        }
    }

    if(pairCount > 0)
    {
        // Process the last batch.
        const ApplyGravityBatchParams batchParams //
            {
                .StartIndexA = startIndexA,
                .StartIndexB = startIndexB,
                .BatchSize = pairCount,
                .BodyX = positions.X,
                .BodyY = positions.Y,
                .BodyZ = positions.Z,
                .InvMasses = invMasses,
                .ForceX = forceX[batches.size()],
                .ForceY = forceY[batches.size()],
                .ForceZ = forceZ[batches.size()],
                .FinishCounter = &finishCounter,
            };

        ApplyGravityBatchParams& params = batches.emplace_back(batchParams);

        if constexpr(kApplyGravityMultithreaded)
        {
            threadPool.Enqueue<ApplyGravityBatch>(&params);
        }
        else
        {
            ApplyGravityBatch(&params);
        }
    }

    if constexpr(kApplyGravityMultithreaded)
    {

        size_t finishCount = finishCounter.load();
        while(finishCount < batches.size())
        {
            finishCounter.wait(finishCount);
            finishCount = finishCounter.load();
        }
    }

    MLG_ASSERT(batches.size() == numBatches);

    double totalPotentialEnergy = 0;

    for(size_t i = 0; i < physNodes.size(); ++i)
    {
        float fx = 0, fy = 0, fz = 0;
        for(const auto& batch : batches)
        {
            fx += batch.ForceX[i];
            fy += batch.ForceY[i];
            fz += batch.ForceZ[i];
        }
        physNodes[i].AddForce(glm::vec3(fx, fy, fz));
    }

    for(const auto& batch : batches)
    {
        totalPotentialEnergy += batch.PotentialEnergyy;
    }

    PerfCounterGlobals::TotalPE.Set(totalPotentialEnergy);
}

void
ApplyExplosionImpulse(Scene& scene, const float magnitude)
{
    constexpr unsigned kRngSeed = 12345;
    std::mt19937 gen(kRngSeed);
    std::uniform_real_distribution<float> dis(0.5, 1);
    std::bernoulli_distribution sign;

    for(PhysicsNode& node : scene.GetAllPhysicsNodes())
    {
        // Randomize the direction of the impulse.
        const glm::vec3 normal //
            {
                dis(gen) * (sign(gen) ? 1.0f : -1.0f),
                dis(gen) * (sign(gen) ? 1.0f : -1.0f),
                dis(gen) * (sign(gen) ? 1.0f : -1.0f),
            };

        const glm::vec3 impulse = glm::normalize(normal) * magnitude;
        node.ApplyImpulse(impulse);
    }
}

void
StopAllMovement(Scene& scene)
{
    constexpr glm::vec3 zeroVelocity{ 0 };

    for(PhysicsNode& node : scene.GetAllPhysicsNodes())
    {
        node.SetLinearVelocity(zeroVelocity);
    }
}

float
ComputeKineticEnergy(const Scene& scene)
{
    float kineticEnergy = 0.0f;

    const std::span<const PhysicsNode> nodes = scene.GetAllPhysicsNodes();

    std::vector<float> linearVelocitiesArrays[3] //
        {
            std::vector<float>(nodes.size()),
            std::vector<float>(nodes.size()),
            std::vector<float>(nodes.size()),
        };
    std::vector<float> invMassesArray(nodes.size());

    const VVec3 linearVelocities //
        {
            .X = linearVelocitiesArrays[0],
            .Y = linearVelocitiesArrays[1],
            .Z = linearVelocitiesArrays[2],
        };
    const std::span<float> invMasses(invMassesArray);

    for(size_t i = 0; i < nodes.size(); ++i)
    {
        const PhysicsNode& node = nodes[i];
        linearVelocities.X[i] = node.GetLinearVelocity().x;
        linearVelocities.Y[i] = node.GetLinearVelocity().y;
        linearVelocities.Z[i] = node.GetLinearVelocity().z;
        invMasses[i] = node.GetInverseMass();
    }

    auto range =
        std::views::zip(invMasses, linearVelocities.X, linearVelocities.Y, linearVelocities.Z);

    for(const auto& [invMass, vx, vy, vz] : range)
    {
        if(0 == invMass)
        {
            continue; // Skip infinite mass bodies
        }

        const float speedSq = (vx * vx) + (vy * vy) + (vz * vz);
        // KE = mv^2 / 2
        kineticEnergy += 0.5f * speedSq / invMass;
    }

    return kineticEnergy;
}

class OrbitApp : public IGame
{
public:
    OrbitApp() = default;
    ~OrbitApp() override = default;
    OrbitApp(const OrbitApp&) = delete;
    OrbitApp& operator=(const OrbitApp&) = delete;
    OrbitApp(OrbitApp&&) = delete;
    OrbitApp& operator=(OrbitApp&&) = delete;

    void Tick(System& system) override;

    bool IsRunning() const override
    {
        return m_Stage != Stage::Stopped;
    }

private:
    enum class Stage
    {
        Init,
        CreatingLevel,
        Running,
        Stopped
    };

    Result<> Init(System& system);

    std::unique_ptr<Level::CreateTask> m_LevelCreateTask;

    std::unique_ptr<Level> m_Level;

    std::optional<CameraActor> m_CameraActor;

    bool m_PauseSim{false};
    bool m_IsCameraActive{false};

    std::vector<glm::vec3> m_SavedLinearVel;
    std::vector<glm::vec3> m_SavedAngularVel;

    DevUi m_DevUi;

    Timer m_FrameTimer;

    Stage m_Stage{ Stage::Init };
};

void
OrbitApp::Tick(System& system)
{
    switch(m_Stage)
    {
        case Stage::Init:
            if(Init(system))
            {
                m_Stage = Stage::CreatingLevel;
            }
            else
            {
                MLG_ERROR("Failed to initialize OrbitApp");
                m_Stage = Stage::Stopped;
            }
            return;

        case Stage::CreatingLevel:
            if(m_LevelCreateTask->IsRunning())
            {
                m_LevelCreateTask->Update();
            }
            else
            {
                auto levelResult = m_LevelCreateTask->Take();

                if(!MLG_VERIFY(levelResult, "Failed to create Level"))
                {
                    m_Stage = Stage::Stopped;
                }
                else
                {
                    m_Level = std::move(*levelResult);
                    Scene& scene = m_Level->GetScene();
                    ApplyRandomVelocities(scene);
                    CameraNode& cameraNode = scene.GetAllCameraNodes().front();
                    m_CameraActor.emplace(system.GetInputMapper(), cameraNode);
                    constexpr float kInitialCameraDistance = 40.0f;
                    constexpr glm::vec3 kInitialCameraPos{ 0, 0, -kInitialCameraDistance };
                    m_CameraActor->SetTranslation(kInitialCameraPos);

                    m_Stage = Stage::Running;
                }

                m_LevelCreateTask.reset();
            }
            return;
        case Stage::Running:
            break;
        case Stage::Stopped:
            return;
    }
    MLG_SCOPED_TIMER(" Frame");

    const float elapsedSeconds = m_FrameTimer.GetElapsedSeconds();

    m_FrameTimer.Restart();

    if(system.ShouldQuit())
    {
        m_Stage = Stage::Stopped;
        return;
    }

    if(system.IsMinimized())
    {
        return;
    }

    const InputMapper& inputMapper = system.GetInputMapper();

    if(inputMapper.IsActionTriggered(CommonActionIds::Quit))
    {
        system.PostQuitEvent();
    }
    if(inputMapper.IsActionTriggered(CommonActionIds::CaptureMouse))
    {
        m_IsCameraActive = true;
        system.SetMouseCaptured(true);
    }
    if(inputMapper.IsActionTriggered(CommonActionIds::ReleaseMouse))
    {
        m_IsCameraActive = false;
        system.SetMouseCaptured(false);
    }
    if(inputMapper.IsActionTriggered(Explode))
    {
        constexpr float kImpulseMagnitude = 5.0f;
        ApplyExplosionImpulse(m_Level->GetScene(), kImpulseMagnitude);
    }
    if(inputMapper.IsActionTriggered(StopAll))
    {
        StopAllMovement(m_Level->GetScene());
    }
    if(inputMapper.IsActionTriggered(Pause))
    {
        m_PauseSim = !m_PauseSim;

        const std::span physNodes = m_Level->GetScene().GetAllPhysicsNodes();

        if(m_PauseSim)
        {
            // Disabling physics nodes clears their velocities, so we save them first.
            m_SavedLinearVel.clear();
            m_SavedAngularVel.clear();
            m_SavedLinearVel.reserve(physNodes.size());
            m_SavedAngularVel.reserve(physNodes.size());

            for(const PhysicsNode& physicsNode : physNodes)
            {
                m_SavedLinearVel.push_back(physicsNode.GetLinearVelocity());
                m_SavedAngularVel.push_back(physicsNode.GetAngularVelocity());
            }
        }

        for(const PhysicsNode& physicsNode : physNodes)
        {
            MLG_ABORTIF(!m_Level->GetScene().SetActive(physicsNode, !m_PauseSim));
        }

        if(!m_PauseSim)
        {
            // Restore saved velocities after re-enabling physics nodes.
            for(size_t i = 0; i < physNodes.size(); ++i)
            {
                physNodes[i].SetLinearVelocity(m_SavedLinearVel[i]);
                physNodes[i].SetAngularVelocity(m_SavedAngularVel[i]);
            }
        }
    }

    if(m_IsCameraActive)
    {
        m_CameraActor->Update(inputMapper, elapsedSeconds);
    }

    Scene& scene = m_Level->GetScene();
    View& view = m_Level->GetView();
    const GpuHelper& gpuHelper = system.GetGpuHelper();

    scene.Update(kPhysicsTimeStep);

    if(!m_PauseSim)
    {
        ApplyGravity(scene, system.GetThreadPool());

        const float kineticEnergy = ComputeKineticEnergy(scene);
        const double totalEnergy = kineticEnergy + PerfCounterGlobals::TotalPE.GetValue();

        PerfCounterGlobals::TotalKE.Set(kineticEnergy);
        PerfCounterGlobals::TotalEnergy.Set(totalEnergy);
    }

    auto target = gpuHelper.GetSwapChainTexture();
    MLG_ABORTIF(!target, "Failed to get swap chain texture");

    if(ImGui::GetFrameCount() > 1)
    {
        // ImGui must render at least one frame to calculate panel sizes.

        const Rect& viewPanelRect = m_DevUi.GetViewPanelRect();

        MLG_ABORTIF(!view.Render(viewPanelRect.GetDimensions()));
        MLG_ABORTIF(!view.Composite(*target, viewPanelRect));
    }

    auto renderGui = [&]() { return m_DevUi.Render(); };

    const ImGuiRenderer& imGuiRenderer = system.GetImGuiRenderer();
    MLG_ABORTIF(!imGuiRenderer.Render(gpuHelper.GetDevice(), *target, renderGui));
}

Result<>
OrbitApp::Init(System& system)
{
    SceneDef sceneDef = CreateSceneDef();

    auto createTaskResult = Level::CreateFromSceneDef(system, std::move(sceneDef));
    MLG_CHECK(createTaskResult, "Failed to create level from scene definition");

    m_LevelCreateTask = std::move(*createTaskResult);

    constexpr ActionMapping actionMappings[] //
        {
            {
                .ActionId = CommonActionIds::Quit,
                .Trigger = InputButton::KeyPressed(SDL_SCANCODE_ESCAPE),
            },
            {
                .ActionId = CommonActionIds::CaptureMouse,
                .Trigger = InputButton::MousePressed(SDL_BUTTON_LEFT),
            },
            {
                .ActionId = CommonActionIds::ReleaseMouse,
                .Trigger = InputButton::MouseReleased(SDL_BUTTON_LEFT),
            },
            {
                .ActionId = Explode,
                .Trigger = InputButton::KeyPressed(SDL_SCANCODE_RETURN),
            },
            {
                .ActionId = StopAll,
                .Trigger = InputButton::KeyPressed(SDL_SCANCODE_BACKSPACE),
            },
            {
                .ActionId = Pause,
                .Trigger = InputButton::KeyPressed(SDL_SCANCODE_F1),
            },
        };

    MLG_CHECK(system.GetInputMapper().AddActionMappings(actionMappings));

    return Result<>::Ok;
}
} // namespace

std::string_view
GetGameName()
{
    return kGameName;
}

std::unique_ptr<IGame>
CreateGame()
{
    return std::make_unique<OrbitApp>();
}