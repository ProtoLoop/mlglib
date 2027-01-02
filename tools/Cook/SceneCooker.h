#pragma once

#include "Cook.h"
#include "Result.h"

#include <filesystem>

/// Input and output directories for the cook tool.
struct SceneCookParams
{
    std::filesystem::path InputFilePath;
    std::filesystem::path OutputDir;

    /// Creates an instance from command line arguments.
    static Result<SceneCookParams> FromArgs(const CmdLineArgs& args);
};

Result<> CookScene(const SceneCookParams& cookParams);