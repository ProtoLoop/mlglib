#pragma once

class FileFetcher;
class GpuHelper;
class ImGuiRenderer;
class InputMapper;
class ThreadPool;
union SDL_Event;
struct SDL_Window;

class System final
{
    friend class Shell;
public:

    System() = delete;
    ~System() = default;
    System(const System&) = delete;
    System& operator=(const System&) = delete;
    System(System&&) = delete;
    System& operator=(System&&) = delete;

    System(SDL_Window& window,
        GpuHelper& gpuHelper,
        FileFetcher& fileFetcher,
        ThreadPool& threadPool,
        InputMapper& inputMapper,
        ImGuiRenderer& imGuiRenderer);

    GpuHelper& GetGpuHelper();
    const GpuHelper& GetGpuHelper() const;

    FileFetcher& GetFileFetcher();
    const FileFetcher& GetFileFetcher() const;

    ThreadPool& GetThreadPool();
    const ThreadPool& GetThreadPool() const;

    const ImGuiRenderer& GetImGuiRenderer() const;

    InputMapper& GetInputMapper();
    const InputMapper& GetInputMapper() const;

    /// Posts a quit event to request the application to terminate.
    void PostQuitEvent();

    /// Captures or releases the mouse cursor. When captured, the cursor is hidden and
    /// relative mouse motion events are generated. When released, the cursor is visible and
    /// absolute mouse motion events are generated.
    /// Returns prior capture state.
    bool SetMouseCaptured(const bool captured);

    /// Returns true if the mouse is currently captured.
    bool IsMouseCaptured() const;

    /// Returns true if the window is currently minimized.
    bool IsMinimized() const;

    /// Returns true if the application should quit (e.g., if a quit event was received).
    bool ShouldQuit() const;

private:
    SDL_Window* m_Window;
    GpuHelper* m_GpuHelper;
    FileFetcher* m_FileFetcher;
    ThreadPool* m_ThreadPool;
    InputMapper* m_InputMapper;
    ImGuiRenderer* m_ImGuiRenderer;

    bool m_ShouldQuit{ false };
};