#pragma once

#include "GpuTypes.h"
#include "TextureFormat.h"
#include "VecMath.h"

#include <memory>
#include <string_view>

struct SDL_Window;
using SDL_MetalView = void*;

class GpuHelper final
{
public:
    /// The preferred texture format for render targets.
    static constexpr wgpu::TextureFormat kRenderTargetFormat = wgpu::TextureFormat::RGBA8Unorm;
    static constexpr wgpu::TextureFormat kDepthBufferFormat = wgpu::TextureFormat::Depth24Plus;

    /// The alignment requirement for a row of texture data in bytes when uploading to the GPU.
    static constexpr size_t kTextureStrideAlignment = 256;

    explicit GpuHelper(SDL_Window* window);
    ~GpuHelper() = default;
    GpuHelper(const GpuHelper&) = delete;
    GpuHelper& operator=(const GpuHelper&) = delete;
    GpuHelper(GpuHelper&&) = delete;
    GpuHelper& operator=(GpuHelper&&) = delete;

    void Update();

    bool IsPending() const;

    bool IsReady() const;

    SDL_Window* GetWindow() const;
    const wgpu::Instance& GetInstance() const;
    const wgpu::Device& GetDevice() const;
    const wgpu::Texture& GetDefaultTexture() const;
    Dimension2d GetScreenDimensions() const;
    Result<GpuRenderTarget> GetSwapChainTexture() const;
    wgpu::TextureFormat GetSwapChainFormat() const;
    bool HasTextureFormat(TextureFormat::FormatIdentifier formatId) const;

    /// Presents the current swap chain texture to the screen.
    Result<> Present() const;

    /// Resizes the swap chain to the given width and height.
    Result<> Resize(const uint32_t width, const uint32_t height);

    /// Creates a render target with the given dimensions and name.
    Result<GpuRenderTarget> CreateRenderTarget(
        const uint32_t width, const uint32_t height, const std::string_view name) const;

    /// Creates a depth buffer with the given dimensions and name.
    Result<GpuDepthTarget> CreateDepthBuffer(
        const uint32_t width, const uint32_t height, const std::string_view name) const;

    /// Creates a depth buffer that can be used with shadow mapping.
    /// The difference between this and a regular depth buffer is that it can
    /// be sampled as a depth texture in shaders.
    Result<GpuDepthTarget> CreateShadowDepthBuffer(
        const uint32_t width, const uint32_t height, const std::string_view name) const;

    /// Creates a staging buffer for copying texture data to the GPU.
    Result<GpuTextureStagingBuffer> CreateTextureStagingBuffer(const uint32_t width,
        const uint32_t height,
        const uint32_t mipCount,
        const TextureFormat& format,
        const std::string_view name) const;

    /// Creates a strongly typed GPU buffer.
    /// The buffer will have capacity for the given number of elements of type T.
    template<typename BufferType>
    Result<BufferType> CreateTypedBuffer(const size_t count, const std::string_view name) const
    {
        const size_t bufferSize = count * sizeof(typename BufferType::value_type);
        auto bufferResult = CreateBuffer(bufferSize, BufferType::usage, name);
        MLG_CHECK(bufferResult, "Failed to create GPU buffer");
        return BufferType::Create(GetDevice(), *bufferResult);
    }

private:

    struct SDL_MetalView_Destroyer
    {
        void operator()(SDL_MetalView metalView) const;
    };

    using SDL_MetalView_Ptr = std::unique_ptr<std::remove_pointer_t<SDL_MetalView>, SDL_MetalView_Destroyer>;

    enum class Stage
    {
        Begin,
        CreatingAdapter,
        CreateAdapterSucceeded,
        CreateAdapterFailed,
        CreatingDevice,
        CreateDeviceSucceeded,
        CreateDeviceFailed,
        Ready,
        Failed
    };

    Result<> CreateAdapter(const wgpu::Instance& instance);
    Result<> CreateDevice();

    Result<wgpu::Buffer> CreateBuffer(
        const size_t size, const wgpu::BufferUsage usage, const std::string_view name) const;

    Result<> ReconfigureSurface() const ;

    Stage m_Stage{ Stage::Begin };

    SDL_Window* m_Window{ nullptr };
    SDL_MetalView_Ptr m_MetalView{ nullptr };
    wgpu::Instance m_Instance{ nullptr };
    wgpu::Adapter m_Adapter{ nullptr };
    wgpu::Device m_Device{ nullptr };
    wgpu::Surface m_Surface{ nullptr };
    mutable wgpu::TextureFormat m_SurfaceFormat{ wgpu::TextureFormat::Undefined };
    wgpu::Texture m_DefaultTexture{ nullptr };

    mutable bool m_IsSurfaceConfigured{ false };
};