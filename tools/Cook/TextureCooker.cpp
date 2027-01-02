#include "TextureCooker.h"

#include "Encoders.h"
#include "Ktx2Writer.h"
#include "MipMapChain.h"
#include "Timer.h"

#include <fstream>

namespace
{

/// Loads a raw texture from the input directory specified in CookDirs.
Result<MipImage>
LoadRawTexture(const std::filesystem::path& srcFilePath)
{
    MLG_INFO("Loading image: {}...", srcFilePath.string());

    std::ifstream stream(srcFilePath, std::ios::binary);
    MLG_CHECK(stream.is_open(), "Failed to open image file for reading: {}", srcFilePath.string());

    std::error_code ec;
    const uintmax_t fileSize = std::filesystem::file_size(srcFilePath, ec);
    MLG_CHECK(!ec, "Failed to get image file size: {} - {}", srcFilePath.string(), ec.message());

    MLG_CHECK(fileSize > 0, "Image file is empty: {}", srcFilePath.string());

    // Make sure the file size fits within an int for stb_image.
    MLG_CHECK(fileSize <= static_cast<uintmax_t>(std::numeric_limits<int>::max()),
        "Image file too large: {}",
        srcFilePath.string());

    std::vector<char> fileData;

    MLG_CHECK(fileSize <= fileData.max_size(), "Image file too large: {}", srcFilePath.string());

    fileData.resize(static_cast<size_t>(fileSize));

    stream.read(fileData.data(), static_cast<std::streamsize>(fileData.size()));
    MLG_CHECK(stream.good(), "Failed to read image file: {}", srcFilePath.string());

    stream.close();

    constexpr int kDesiredChannels = TextureFormat::kDefaultChannelCount;

    int imgWidth = 0, imgHeight = 0, imgChannelsInFile = 0;
    const int len = static_cast<int>(fileData.size());
    const void* p = fileData.data();
    stbi_uc* imgData = stbi_load_from_memory(static_cast<const stbi_uc*>(p),
        len,
        &imgWidth,
        &imgHeight,
        &imgChannelsInFile,
        kDesiredChannels);

    MLG_CHECK(imgData, "Failed to decode image: {}", stbi_failure_reason());

    StbDataPtr stbData(imgData);

    const uint32_t uImgWidth = static_cast<uint32_t>(imgWidth);
    const uint32_t uImgHeight = static_cast<uint32_t>(imgHeight);

    MLG_CHECK(imgWidth > 0 && imgHeight > 0,
        "Invalid image dimensions: {}x{}",
        imgWidth,
        imgHeight);

    return MipImage::Create(uImgWidth, uImgHeight, TextureFormat::GetRGBA(), std::move(stbData));
}

/// Writes a mipmapped texture to the output directory in KTX2 format.
Result<>
WriteTexture(const std::filesystem::path& srcFilePath, const std::filesystem::path& dstDir, const MipMapChain& mipmapChain)
{
    // Ensure the output directory exists before writing the texture.
    std::error_code ec;
    std::filesystem::create_directories(dstDir, ec);
    MLG_CHECK(!ec, "Failed to create output directory: {} - {}", dstDir.string(), ec.message());

    const std::string extension =
        std::format("{}.ktx2", mipmapChain.GetFormat().GetExtension().AsStringView());

    const std::filesystem::path dstFilePath =
        (dstDir / srcFilePath.filename()).replace_extension(extension);

    MLG_INFO("Writing: {} -> {}...", srcFilePath.string(), dstFilePath.string());

    MLG_CHECK(WriteKtx2(dstFilePath, mipmapChain));

    return Result<>::Ok;
}
}   // namespace

Result<>
CookTexture(const TextureCookParams& params)
{
    Timer timer;
    timer.Start();

    auto rawImageResult = LoadRawTexture(params.SrcFilePath);
    MLG_CHECK(rawImageResult);

    MipImage baseMip = std::move(*rawImageResult);

    // Create one block aligned mip chain for all encodings.
    // This works ok when using bc7 and astc4x4 because they have the same block size.
    // But if we ever use a different block size for ASTC, we may need to handle it differently.

    const TextureFormat& bc7Format = TextureFormat::GetBC7();
    const TextureFormat& astcFormat = TextureFormat::GetASTC();

    const size_t bc7BlockAlignedWidth = bc7Format.GetBlockAlignedWidth(baseMip.GetWidth());
    const size_t bc7BlockAlignedHeight = bc7Format.GetBlockAlignedHeight(baseMip.GetHeight());
    const size_t astcBlockAlignedWidth = astcFormat.GetBlockAlignedWidth(baseMip.GetWidth());
    const size_t astcBlockAlignedHeight = astcFormat.GetBlockAlignedHeight(baseMip.GetHeight());

    const size_t blockAlignedWidth = std::max(bc7BlockAlignedWidth, astcBlockAlignedWidth);
    const size_t blockAlignedHeight = std::max(bc7BlockAlignedHeight, astcBlockAlignedHeight);

    if(baseMip.GetWidth() != blockAlignedWidth || baseMip.GetHeight() != blockAlignedHeight)
    {
        auto resizeResult = baseMip.Resize(static_cast<uint32_t>(blockAlignedWidth),
            static_cast<uint32_t>(blockAlignedHeight));
        MLG_CHECK(resizeResult, "Failed to resize base image to block aligned dimensions.");
        baseMip = std::move(*resizeResult);
    }

    auto mipChainResult = MipMapChain::Create(std::move(baseMip));
    MLG_CHECK(mipChainResult, "Failed to generate mip chain for texture: {}", params.SrcFilePath.string());

    auto bc7Result = EncodeBC7(*mipChainResult, params.SrcFilePath.string());
    MLG_CHECK(bc7Result, "Failed to encode BC7 texture: {}", params.SrcFilePath.string());

    auto astcResult = EncodeASTC(*mipChainResult, params.SrcFilePath.string());
    MLG_CHECK(astcResult, "Failed to encode ASTC texture: {}", params.SrcFilePath.string());

    MLG_CHECK(WriteTexture(params.SrcFilePath, params.DstDirPath, *bc7Result));
    MLG_CHECK(WriteTexture(params.SrcFilePath, params.DstDirPath, *astcResult));
    MLG_CHECK(WriteTexture(params.SrcFilePath, params.DstDirPath, *mipChainResult));

    MLG_INFO("Cooked texture: {} in {} s", params.SrcFilePath.string(), timer.GetElapsedSeconds());

    return Result<>::Ok;
}