
#include "GpuHelper.h"
#include "IGame.h"
#include "ImGuiRenderer.h"
#include "Level.h"
#include "Log.h"
#include "PerfMetrics.h"
#include "ResourceBundle.h"
#include "Scene.h"
#include "System.h"
#include "View.h"

#include <imgui.h>
#include <memory>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

namespace
{
constexpr const char* kGameName = "EmTriangle";

Result<>
RenderGui()
{
    ImGui::SetNextWindowSize(ImVec2(0, 0)); // Auto-fit both width and height
    ImGui::Begin("Counters");

    constexpr size_t kMaxPerfStats = 256;

    const PerfStats* perfStats[kMaxPerfStats];
    std::span<const PerfStats*> perfStatsSpan(perfStats);
    const size_t counterCount = PerfMetrics::SampleCounters(perfStatsSpan);
    for(const auto* counterStat : perfStatsSpan.first(counterCount))
    {
        const char* units = counterStat->GetCategoryId() == PerfTimerCategory::Id ? "ms" : "";
        const auto text = InlineString<>::Format("{}: {:.3f} {}",
            counterStat->GetName(),
            counterStat->GetEMA(),
            units);
        ImGui::TextUnformatted(text.c_str());
    }

    ImGui::End();

    return Result<>::Ok;
}

Result<SceneDef>
CreateScene()
{
    std::vector<Vertex> triangleVertices = //
        {
            { .pos{ 0.0f, 0.5f, 0.0f },
                .normal{ 0.0f, 0.0f, -1.0f },
                .uvs{ { .u = 1, .v = 1 } } }, // 0
            { .pos{ 0.5f, 0.0f, 0.0f },
                .normal{ 0.0f, 0.0f, -1.0f },
                .uvs{ { .u = 0, .v = 1 } } }, // 1
            { .pos{ -0.5f, 0.0f, 0.0f },
                .normal{ 0.0f, 0.0f, -1.0f },
                .uvs{ { .u = 0, .v = 0 } } }, // 2
        };

    std::vector<VertexIndex> triangleIndices = { 0, 1, 2 };

    SceneDef sceneDef //
        {
            .ModelDefs //
            {
                {
                    .Name{ "Triangle" },
                    .MeshDefs //
                    { {
                        .Vertices{ std::move(triangleVertices) },
                        .Indices{ std::move(triangleIndices) },
                        .MaterialDef //
                        {
                            .BaseTexturePath{ "images/Ant.png" },
                            .Color{ "#FFA500"_rgba },
                            .Metalness = 0,
                            .Roughness = 0,
                        },
                    } },
                },
            },
            .NodeDefs //
            {
                {
                    .Name{ "TriangleNode" },
                    .Transform{},
                    .Model = ModelRef{ .Name{ "Triangle" } },
                },
            },
        };

    return sceneDef;
}

class TriangleApp : public IGame
{
public:
    TriangleApp() = default;
    ~TriangleApp() override = default;
    TriangleApp(const TriangleApp&) = delete;
    TriangleApp& operator=(const TriangleApp&) = delete;
    TriangleApp(TriangleApp&&) = delete;
    TriangleApp& operator=(TriangleApp&&) = delete;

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

    Result<> Render(System& system);

    std::unique_ptr<Level::CreateTask> m_LevelCreateTask;

    std::unique_ptr<Level> m_Level;

    Timer m_FrameTimer;

    Stage m_Stage{ Stage::Init };
};

Result<>
TriangleApp::Init(System& system)
{
    auto sceneDef = CreateScene();
    MLG_CHECK(sceneDef, "Failed to create SceneDef");

    auto createTaskResult = Level::CreateFromSceneDef(system, std::move(*sceneDef));
    MLG_CHECK(createTaskResult, "Failed to create level from scene definition");

    m_LevelCreateTask = std::move(*createTaskResult);

    return Result<>::Ok;
}

void
TriangleApp::Tick(System& system)
{
    const float elapsedSeconds = m_FrameTimer.GetElapsedSeconds();

    m_FrameTimer.Restart();

    switch(m_Stage)
    {
        case Stage::Init:
            if(Init(system))
            {
                m_Stage = Stage::CreatingLevel;
            }
            else
            {
                MLG_ERROR("Failed to initialize TriangleApp");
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
                    m_Stage = Stage::Running;
                }

                m_LevelCreateTask.reset();
            }
            break;

        case Stage::Running:
            if(system.ShouldQuit())
            {
                m_Stage = Stage::Stopped;
            }
            else if(!system.IsMinimized())
            {
                CameraNode& cameraNode = m_Level->GetScene().GetAllCameraNodes().front();
                cameraNode.SetTranslation({ 0, 0, -4 });

                m_Level->GetScene().Update(elapsedSeconds);

                if(!MLG_VERIFY(Render(system), "Failed to render view"))
                {
                    m_Stage = Stage::Stopped;
                }
            }
            break;

        case Stage::Stopped:
            break;
    }
}

Result<>
TriangleApp::Render(System& system)
{
    const GpuHelper& gpuHelper = system.GetGpuHelper();

    MLG_CHECK(m_Level->GetView().Render(gpuHelper.GetScreenDimensions()),
        "Failed to render view");

    auto target = gpuHelper.GetSwapChainTexture();
    MLG_CHECK(target, "Failed to get swap chain texture");

    MLG_CHECK(m_Level->GetView().Composite(*target), "Failed to composite view");

    MLG_CHECK(system.GetImGuiRenderer().Render(gpuHelper.GetDevice(), *target, RenderGui),
        "Failed to render ImGui");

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
    return std::make_unique<TriangleApp>();
}