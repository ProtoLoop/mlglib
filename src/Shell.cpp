#define SDL_MAIN_USE_CALLBACKS 1

#include "Shell.h"

#include "PerfMetrics.h"

#include <imgui_impl_sdl3.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_main.h>

namespace
{

//NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
perf::PerfGroup ShellStatGroup("Shell");
perf::Timer FrameTimer("Frame", ShellStatGroup);
//NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void
InitializeSDL()
{
    MLG_ABORTIF(!SDL_Init(SDL_INIT_VIDEO), "Failed to initialize SDL: {}", SDL_GetError());
}

SDL_Window*
CreateSdlWindow(const std::string_view appName)
{
    InitializeSDL();
    const char* videoDriver = SDL_GetCurrentVideoDriver();
    MLG_INFO("SDL Video Driver: {}", videoDriver ? videoDriver : "<none>");

    int displayCount = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&displayCount);

    MLG_INFO("SDL Display Count: {}", displayCount);

    const std::span<const SDL_DisplayID> displayIdSpan(displays, static_cast<size_t>(displayCount));

    for(const SDL_DisplayID displayId : displayIdSpan)
    {
        SDL_Rect bounds{};

        if(SDL_GetDisplayBounds(displayId, &bounds))
        {
            MLG_INFO("  SDL Display id={}, bounds={}x{}+{}+{}",
                displayId,
                bounds.w,
                bounds.h,
                bounds.x,
                bounds.y);
        }
    }

    SDL_free(displays);

    SDL_Rect displayRect;
    const SDL_DisplayID primaryDisplay = SDL_GetPrimaryDisplay();
    MLG_ABORTIF(!SDL_GetDisplayUsableBounds(primaryDisplay, &displayRect), SDL_GetError());
    const int winW = displayRect.w * 3 / 4; // 0.75
    const int winH = displayRect.h * 3 / 4; // 0.75

    SDL_WindowFlags windowFlags = SDL_WINDOW_RESIZABLE;

#if defined(__APPLE__)
    windowFlags |= SDL_WINDOW_METAL;
#endif

    const InlineString<64> windowTitle(appName);
    SDL_Window* window = SDL_CreateWindow(windowTitle.c_str(), winW, winH, windowFlags);
    MLG_ABORTIF(!window, SDL_GetError());

    SDL_ShowWindow(window);
    SDL_SyncWindow(window);

    return window;
}
} // namespace

Shell::Shell(const std::string_view appName, std::unique_ptr<IGame> game)
    : m_Window(CreateSdlWindow(appName)),
      m_GpuHelper(m_Window),
      m_Game(std::move(game))
{
}

Shell::~Shell()
{
    if(m_Window)
    {
        SDL_DestroyWindow(m_Window);
    }

    SDL_Quit();
}

bool
Shell::IsRunning() const
{
    return m_Stage != Stage::Stopped;
}

void
Shell::Tick()
{
    m_GpuHelper->Update();
    m_FileFetcher.Tick();
    m_InputMapper.ProcessInput();

    switch(m_Stage)
    {
        case Stage::CreatingGpuHelper:
            if(m_GpuHelper->IsReady())
            {
                m_ImGuiRenderer = ImGuiRenderer{ *m_GpuHelper };
                m_System.emplace(*m_Window,
                    *m_GpuHelper,
                    m_FileFetcher,
                    m_ThreadPool,
                    m_InputMapper,
                    *m_ImGuiRenderer);

                m_Stage = Stage::Running;
            }
            else if(!m_GpuHelper->IsPending())
            {
                MLG_ERROR("Failed to create GPU helper");
                m_Stage = Stage::Shutdown;
            }
            break;

        case Stage::Running:
        {
            MLG_PERF_SCOPE(FrameTimer);

            m_System->m_ShouldQuit = m_ShouldQuit;

            if(m_Game && m_Game->IsRunning())
            {
                m_Game->Tick(*m_System);

                if(!m_GpuHelper->Present())
                {
                    MLG_ERROR("Failed to present backbuffer");
                }
            }
            else
            {
                m_Stage = Stage::Shutdown;
            }
        }
        break;

        case Stage::Shutdown:
            MLG_INFO("Shutting down...");
            perf::LogCounters();
            m_Stage = Stage::Stopped;
            break;

        case Stage::Stopped:
            MLG_INFO("Stopped");
            break;
    }
}

void
Shell::ProcessSdlEvent(const SDL_Event& sdlEvent)
{
    // Handle quit events before determining if we should early out
    // due to not yet in Stage::Running
    if(SDL_EVENT_QUIT == sdlEvent.type)
    {
        m_ShouldQuit = true;
    }

    if(Stage::Running != m_Stage)
    {
        return;
    }

    ImGui_ImplSDL3_ProcessEvent(&sdlEvent);

    switch(sdlEvent.type)
    {
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED:
        case SDL_EVENT_WINDOW_MINIMIZED:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            m_InputMapper.Clear();
            break;

        // case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        {
            const uint32_t newWidth = static_cast<uint32_t>(sdlEvent.window.data1);
            const uint32_t newHeight = static_cast<uint32_t>(sdlEvent.window.data2);
            if(!MLG_VERIFY(m_GpuHelper->Resize(newWidth, newHeight)))
            {
                m_System->PostQuitEvent();
            }
        }
        break;

        default:
            break;
    }

    if(m_System->IsMinimized() || m_System->ShouldQuit())
    {
        return;
    }

    switch(sdlEvent.type)
    {
        case SDL_EVENT_KEY_DOWN:
            m_InputMapper.OnButtonPressed(InputButtonDevice::Keyboard,
                static_cast<unsigned>(sdlEvent.key.scancode));
            break;

        case SDL_EVENT_KEY_UP:
            m_InputMapper.OnButtonReleased(InputButtonDevice::Keyboard,
                static_cast<unsigned>(sdlEvent.key.scancode));
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            m_InputMapper.OnButtonPressed(InputButtonDevice::Mouse,
                static_cast<unsigned>(sdlEvent.button.button));
            break;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            m_InputMapper.OnButtonReleased(InputButtonDevice::Mouse,
                static_cast<unsigned>(sdlEvent.button.button));
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            if(sdlEvent.wheel.x != 0)
            {
                m_InputMapper.OnAxis(InputAxisDevice::MouseWheel,
                    InputAxisIdentifier::X,
                    sdlEvent.wheel.x);
            }

            if(sdlEvent.wheel.y != 0)
            {
                m_InputMapper.OnAxis(InputAxisDevice::MouseWheel,
                    InputAxisIdentifier::Y,
                    sdlEvent.wheel.y);
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            if(sdlEvent.motion.xrel != 0)
            {
                m_InputMapper.OnAxis(InputAxisDevice::Mouse,
                    InputAxisIdentifier::X,
                    sdlEvent.motion.xrel);
            }

            if(sdlEvent.motion.yrel != 0)
            {
                m_InputMapper.OnAxis(InputAxisDevice::Mouse,
                    InputAxisIdentifier::Y,
                    sdlEvent.motion.yrel);
            }
            break;

        default:
            break;
    }
}

System&
Shell::GetSystem()
{
    return *m_System;
}

void
Shell::Quit()
{
    m_Game.reset();
    m_ImGuiRenderer.reset();
    m_GpuHelper.reset();
    if(m_Window)
    {
        SDL_DestroyWindow(m_Window);
        m_Window = nullptr;
    }
}

SDL_AppResult
SDL_AppInit(void** appstate, int, char**)
{
    Log::SetLevel(Log::Level::Debug);

    static Shell shell(GetGameName(), CreateGame());

    *appstate = &shell;

    return SDL_APP_CONTINUE;
}

SDL_AppResult
SDL_AppEvent(void* appstate, SDL_Event* event)
{
    Shell* shell = static_cast<Shell*>(appstate);
    shell->ProcessSdlEvent(*event);
    return SDL_APP_CONTINUE;
}

SDL_AppResult
SDL_AppIterate(void* appstate)
{
    perf::Sample();

    Shell* shell = static_cast<Shell*>(appstate);
    if(shell->IsRunning())
    {
        shell->Tick();
        return SDL_APP_CONTINUE;
    }
    else
    {
        return SDL_APP_SUCCESS;
    }
}

void
SDL_AppQuit(void* appstate, SDL_AppResult)
{
    Shell* shell = static_cast<Shell*>(appstate);
    shell->Quit();
}