#pragma once

#include "Result.h"

#include <filesystem>

/// Parameters for cooking a texture.
struct TextureCookParams
{
    std::filesystem::path SrcFilePath;
    std::filesystem::path DstDirPath;
};

Result<> CookTexture(const TextureCookParams& params);