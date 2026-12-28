    #include "CameraActor.h"
#include "CommonActionIds.h"
#include "GpuColorPass.h"
#include "GpuHelper.h"
#include "IGame.h"
#include "ImGuiRenderer.h"
#include "InputMapper.h"
#include "Level.h"
#include "PerfMetrics.h"
#include "Scene.h"
#include "System.h"
#include "VecMath.h"
#include "View.h"

#include <imgui.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

namespace
{
constexpr const char* kGameName = "Viewer";

Result<>
RenderGui()
{
#if defined(NDEBUG)
    constexpr const char* buildType = "Release";
#else
    constexpr const char* buildType = "Debug";
#endif

    constexpr const char* backend = "Dawn";

    auto title = std::format("Counters: {}/{}", buildType, backend);

    ImGui::SetNextWindowSize(ImVec2(0, 0)); // Auto-fit both width and height
    ImGui::Begin(title.c_str());

    constexpr size_t kMaxPerfStats = 256;

    const PerfStats* perfStats[kMaxPerfStats];
    std::span<const PerfStats*> perfStatsSpan(perfStats);

    // Timers
    size_t counterCount = PerfMetrics::SampleCounters<PerfTimerCategory>(perfStatsSpan);

    std::span<const PerfStats*> sortedCounters = perfStatsSpan.first(counterCount);

    std::ranges::sort(sortedCounters, {}, &PerfStats::GetName);

    for(const auto* counterStat : sortedCounters)
    {
        const auto text =
            InlineString<>::Format("{}: {:.3f} ms", counterStat->GetName(), counterStat->GetEMA());
        ImGui::TextUnformatted(text.c_str());
    }

    // Other counters
    counterCount = PerfMetrics::SampleCounters<>(perfStatsSpan);

    sortedCounters = perfStatsSpan.first(counterCount);

    std::ranges::sort(sortedCounters, {}, &PerfStats::GetName);

    for(const auto* counterStat : sortedCounters)
    {
        const auto text =
            InlineString<>::Format("{}: {:.3f}", counterStat->GetName(), counterStat->GetEMA());
        ImGui::TextUnformatted(text.c_str());
    }

    ImGui::End();

    return Result<>::Ok;
}

Result<std::unique_ptr<Level::CreateTask>>
LoadLevel(System& system, const FilePath& path)
{
    const std::string_view extOrig = path.GetExtension();
    char buf[FilePath::StringStorageType::kMaxLength];

    const std::span<char> destination(buf);

    std::ranges::transform(extOrig,
        destination.begin(),
        [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });

    const std::string_view ext(destination.data(), extOrig.size());

    std::unique_ptr<Level::CreateTask> createTask;

    if(ext == ".gltf")
    {
        auto createTaskResult = Level::CreateFromGltf(system, path);
        MLG_CHECK(createTaskResult, "Failed to create level from glTF");

        createTask = std::move(*createTaskResult);
    }

    if(ext == ".bin")
    {
        auto createTaskResult = Level::CreateFromBundle(system, path);
        MLG_CHECK(createTaskResult, "Failed to create level from bundle");

        createTask = std::move(*createTaskResult);
    }

    return createTask;
}

// constexpr const char* SPONZA_PATH = "main_sponza/NewSponza_Main_glTF_003.gltf";
constexpr const char* SPONZA_PATH = "main_sponza_bin/NewSponza_Main_glTF_003.bin";

class ViewerApp : public IGame
{
public:
    ViewerApp() = default;
    ~ViewerApp() override = default;
    ViewerApp(const ViewerApp&) = delete;
    ViewerApp& operator=(const ViewerApp&) = delete;
    ViewerApp(ViewerApp&&) = delete;
    ViewerApp& operator=(ViewerApp&&) = delete;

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

    std::optional<CameraActor> m_CameraActor;

    bool m_IsCameraActive{ false };

    Timer m_FrameTimer;

    Timer m_LevelCreateTimer;

    Stage m_Stage{ Stage::Init };
};

Result<>
ViewerApp::Init(System& system)
{
    m_LevelCreateTimer.Start();
    const auto sponzaModelPath = DirectoryPath::GetCurrentDirectory().Join(SPONZA_PATH);
    MLG_CHECK(sponzaModelPath, "Failed to get sponza model path");
    auto loadLevelResult = LoadLevel(system, *sponzaModelPath);
    MLG_CHECK(loadLevelResult, "Failed to load level");

    m_LevelCreateTask = std::move(*loadLevelResult);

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
        };

    MLG_CHECK(system.GetInputMapper().AddActionMappings(actionMappings));

    return Result<>::Ok;
}

void
ViewerApp::Tick(System& system)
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
                MLG_ERROR("Failed to initialize ViewerApp");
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
                m_LevelCreateTimer.Stop();
                MLG_INFO("Level create time: {} seconds", m_LevelCreateTimer.GetElapsedSeconds());

                auto levelResult = m_LevelCreateTask->Take();

                if(!MLG_VERIFY(levelResult, "Failed to create Level"))
                {
                    m_Stage = Stage::Stopped;
                }
                else
                {
                    m_Level = std::move(*levelResult);
                    Scene& scene = m_Level->GetScene();
                    CameraNode& cameraNode = scene.GetAllCameraNodes().front();
                    m_CameraActor.emplace(system.GetInputMapper(), cameraNode);

                    constexpr float kDefaultCameraHeight = 2.0f;
                    constexpr float kDefaultCameraYaw = 90.0f; // Degrees

                    const Radiansf cameraYaw = Radiansf::FromDegrees(kDefaultCameraYaw);
                    const UnitQuatf cameraRot = UnitQuatf(cameraYaw, glm::vec3{ 0, 1, 0 });
                    const glm::vec3 cameraPos{ 0, kDefaultCameraHeight, 0 };

                    m_CameraActor->SetTranslation(cameraPos);
                    m_CameraActor->SetRotation(cameraRot);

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

    MLG_SCOPED_TIMER("Frame");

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

    if(m_IsCameraActive)
    {
        m_CameraActor->Update(inputMapper, elapsedSeconds);
    }

    Scene& scene = m_Level->GetScene();
    View& view = m_Level->GetView();
    const GpuHelper& gpuHelper = system.GetGpuHelper();

    scene.Update(elapsedSeconds);

    auto target = gpuHelper.GetSwapChainTexture();
    MLG_ABORTIF(!target, "Failed to get swap chain texture");

    MLG_ABORTIF(!view.Render(gpuHelper.GetScreenDimensions()));
    MLG_ABORTIF(!view.Composite(*target));

    const ImGuiRenderer& imGuiRenderer = system.GetImGuiRenderer();
    MLG_ABORTIF(!imGuiRenderer.Render(gpuHelper.GetDevice(), *target, RenderGui));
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
    return std::make_unique<ViewerApp>();
}