#include "System.h"

#include "FileFetcher.h"
#include "GpuHelper.h"
#include "ImGuiRenderer.h"
#include "InputMapper.h"
#include "ThreadPool.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>

System::System(SDL_Window& window,
    GpuHelper& gpuHelper,
    FileFetcher& fileFetcher,
    ThreadPool& threadPool,
    InputMapper& inputMapper,
    ImGuiRenderer& imGuiRenderer)
    : m_Window(&window),
      m_GpuHelper(&gpuHelper),
      m_FileFetcher(&fileFetcher),
      m_ThreadPool(&threadPool),
      m_InputMapper(&inputMapper),
      m_ImGuiRenderer(&imGuiRenderer)
{
}

GpuHelper&
System::GetGpuHelper()
{
    return *m_GpuHelper;
}

const GpuHelper&
System::GetGpuHelper() const
{
    return *m_GpuHelper;
}

FileFetcher&
System::GetFileFetcher()
{
    return *m_FileFetcher;
}

const FileFetcher&
System::GetFileFetcher() const
{
    return *m_FileFetcher;
}

ThreadPool&
System::GetThreadPool()
{
    return *m_ThreadPool;
}

const ThreadPool&
System::GetThreadPool() const
{
    return *m_ThreadPool;
}

const ImGuiRenderer&
System::GetImGuiRenderer() const
{
    return *m_ImGuiRenderer;
}

InputMapper&
System::GetInputMapper()
{
    return *m_InputMapper;
}

const InputMapper&
System::GetInputMapper() const
{
    return *m_InputMapper;
}

void
//NOLINTNEXTLINE(readability-convert-member-functions-to-static)
System::PostQuitEvent()
{
    SDL_Event event;
    event.quit = SDL_QuitEvent //
        {
            .type = SDL_EVENT_QUIT,
            .timestamp = SDL_GetTicksNS(),
        };

    SDL_PushEvent(&event);
}

bool
System::SetMouseCaptured(const bool captured)
{
    const bool wasCaptured = IsMouseCaptured();
    SDL_SetWindowRelativeMouseMode(m_Window, captured);

    return wasCaptured;
}

bool
System::IsMouseCaptured() const
{
    return SDL_GetWindowRelativeMouseMode(m_Window);
}

bool
System::IsMinimized() const
{
    return SDL_GetWindowFlags(m_Window) & SDL_WINDOW_MINIMIZED;
}

bool
System::ShouldQuit() const
{
    return m_ShouldQuit;
}