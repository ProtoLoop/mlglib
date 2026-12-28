#pragma once

#include "Result.h"

#include <memory>

struct ImGuiContext;
class GpuHelper;

template<typename Tag> class GpuTextureTarget;
using GpuRenderTarget = GpuTextureTarget<struct RenderTarget>;

namespace wgpu
{
class Device;
class Texture;
} // namespace wgpu

class ImGuiRenderer
{
public:

    explicit ImGuiRenderer(const GpuHelper& gpuHelper);
    ~ImGuiRenderer();
    ImGuiRenderer(const ImGuiRenderer&) = delete;
    ImGuiRenderer& operator=(const ImGuiRenderer&) = delete;
    ImGuiRenderer(ImGuiRenderer&&) = default;
    ImGuiRenderer& operator=(ImGuiRenderer&&) = default;

    template<typename Func>
    Result<> Render(const wgpu::Device& gpuDevice, const GpuRenderTarget& target, Func& renderFunc) const
    {
        static_assert(std::is_invocable_r_v<Result<>, Func>,
            "renderFunc must be callable with signature Result<> func()");

        MLG_CHECK(m_Context, "ImGuiRenderer is not initialized");

        MLG_CHECK(NewFrame(target));

        MLG_CHECK(renderFunc());

        MLG_CHECK(Composite(gpuDevice, target));

        return Result<>::Ok;
    }

private:

    struct ImGuiContext_Destroyer
    {
        void operator()(ImGuiContext* context) const;
    };

    using ImGuiContextPtr = std::unique_ptr<ImGuiContext, ImGuiContext_Destroyer>;

    Result<> NewFrame(const GpuRenderTarget& target) const;

    Result<> Composite(const wgpu::Device& gpuDevice, const GpuRenderTarget& target) const;

    ImGuiContextPtr m_Context{ nullptr };
};