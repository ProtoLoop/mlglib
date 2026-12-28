#pragma once

#include "FileFetcher.h"
#include "GpuHelper.h"
#include "IGame.h"
#include "ImGuiRenderer.h"
#include "InputMapper.h"
#include "System.h"
#include "ThreadPool.h"

#include <memory>
#include <optional>

class Shell
{
public:
    Shell(const std::string_view appName, std::unique_ptr<IGame> game);
    ~Shell();
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Shell(Shell&&) = delete;
    Shell& operator=(Shell&&) = delete;

    bool IsRunning() const;

    void Tick();

    void ProcessSdlEvent(const SDL_Event& event);

    System& GetSystem();

    void Quit();

private:

    enum class Stage
    {
        CreatingGpuHelper,
        Running,
        Shutdown,
        Stopped
    };

    SDL_Window* m_Window{ nullptr };
    std::optional<GpuHelper> m_GpuHelper;
    std::optional<ImGuiRenderer> m_ImGuiRenderer;
    FileFetcher m_FileFetcher;
    ThreadPool m_ThreadPool;
    InputMapper m_InputMapper;

    std::optional<System> m_System;

    std::unique_ptr<IGame> m_Game;

    Stage m_Stage{ Stage::CreatingGpuHelper };

    bool m_ShouldQuit{ false };
};