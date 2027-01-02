
#include "Cook.h"
#include "Log.h"
#include "SceneCooker.h"
#include "TextureCooker.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string_view>
#include <sys/types.h>
#include <system_error>
#include <vector>

namespace
{

void
Usage()
{
    std::cout << "Usage: cook <texture|scene> -i <input file> -o <output directory>" << '\n';
}

Result<std::vector<std::string>>
ExpandResponseFile(const char* responseFile)
{
    std::vector<std::string> args;
    std::ifstream file(responseFile);
    MLG_CHECK(file.is_open(), "Failed to open response file: {}", responseFile);

    std::string line;
    while(std::getline(file, line))
    {
        args.push_back(line);
    }

    return std::move(args);
}

// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
CmdLineArgs
ParseArgs(const std::span<const std::string_view> argsSpan)
{
    std::string inputFile;
    std::string outputDir;
    CmdLineArgs::CookType cookType{ CmdLineArgs::CookType::Invalid };

    if(argsSpan.size() > 1)
    {
        if(argsSpan[1] == "texture")
        {
            cookType = CmdLineArgs::CookType::Texture;
        }
        else if(argsSpan[1] == "scene")
        {
            cookType = CmdLineArgs::CookType::Scene;
        }

        for(size_t i = 2; i < argsSpan.size(); ++i)
        {
            if(argsSpan[i] == "-i" && i + 1 < argsSpan.size())
            {
                inputFile = std::string(argsSpan[++i]);
            }
            else if(argsSpan[i] == "-o" && i + 1 < argsSpan.size())
            {
                outputDir = std::string(argsSpan[++i]);
            }
        }
    }

    return CmdLineArgs //
        {
            .Type = cookType,
            .InputFile = std::move(inputFile),
            .OutputDir = std::move(outputDir),
        };
}
// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

Result<>
CreateOutputDir(const std::filesystem::path& outDir)
{
    MLG_CHECK(!outDir.empty(), "Output directory is not specified");

    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);

    MLG_CHECK(!ec, "Failed to create output directory: {} - {}", outDir.string(), ec.message());

    ec.clear();

    const std::filesystem::file_status outDirStatus = std::filesystem::status(outDir, ec);

    MLG_CHECK(!ec, "Failed to get status of output directory: {}", ec.message());

    ec.clear();

    MLG_CHECK(std::filesystem::exists(outDirStatus),
        "Output directory does not exist: {}",
        outDir.string());

    MLG_CHECK(std::filesystem::is_directory(outDirStatus),
        "Output path is not a directory: {}",
        outDir.string());

    return Result<>::Ok;
}

Result<>
CookTexture(const CmdLineArgs& args)
{
    const TextureCookParams params //
        {
            .SrcFilePath = args.InputFile,
            .DstDirPath = args.OutputDir,
        };

    return CookTexture(params);
}

Result<>
CookScene(const CmdLineArgs& args)
{
    MLG_TRY_ASSIGN(const auto sceneCookParams, SceneCookParams::FromArgs(args));

    return CookScene(sceneCookParams);
}

} // namespace

int
main(int argc, char** argv)
{
    Log::SetLevel(Log::Level::Trace);

    const std::span<char*> origArgs(argv, static_cast<size_t>(argc));

    std::vector<std::string> expandedArgs;

    // Response files are indicated by an '@' character at the beginning of the first argument.
    // If the first arg is a response file then all args should be read from the response file
    // and the response file arg will be the only arg read from the cmd line.

    //NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    if(origArgs.size() > 1 && origArgs[1][0] == '@')
    {
        // Expand response file arguments and set current working directory to the response file's
        // directory.

        // Args are one per line in the response file.
        // E.g. args like -i "foo" -o "bar" would be written as:
        // -i
        // "foo"
        // -o
        // "bar"

        const char* responseFile = origArgs[1] + 1;

        auto responseArgsResult = ExpandResponseFile(responseFile);
        if(!responseArgsResult)
        {
            MLG_ERROR("Failed to expand response file: {}", responseFile);
            return 1;
        }
        expandedArgs = std::move(*responseArgsResult);

        const std::filesystem::path responseFilePath = responseFile;

        // Change the current working directory to the response file's parent directory.
        const std::filesystem::path parentPath = responseFilePath.parent_path();

        // If the parent path is empty then we don't need to change the current working directory.
        if(!parentPath.empty())
        {
            std::error_code ec;
            std::filesystem::current_path(parentPath, ec);
            if(ec)
            {
                MLG_ERROR("Failed to set current working directory: {} - {}",
                    parentPath.string(),
                    ec.message());
                return 1;
            }
        }
    }
    else
    {
        // Skip the program name (first argument)
        for(const char* arg : origArgs.subspan(1))
        {
            expandedArgs.emplace_back(arg);
        }
    }
    //NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

    std::error_code ec;
    auto cwd = std::filesystem::current_path(ec);
    if(ec)
    {
        MLG_ERROR("Failed to get current working directory: {}", ec.message());
        return 1;
    }
    MLG_INFO("Current working directory: {}", cwd.string());

    std::vector<std::string_view> args;

    // + 1 for the program name
    args.reserve(expandedArgs.size() + 1);

    args.emplace_back(origArgs[0]);

    for(const std::string& arg : expandedArgs)
    {
        args.emplace_back(arg);
    }

    const CmdLineArgs cmdArgs = ParseArgs(args);
    
    if(!cmdArgs.IsValid())
    {
        Usage();
        return 1;
    }

    if(!CreateOutputDir(cmdArgs.OutputDir))
    {
        Usage();
        return 1;
    }

    if(cmdArgs.Type == CmdLineArgs::CookType::Texture)
    {
        const Result<> result = CookTexture(cmdArgs);
        if(!result)
        {
            Usage();
            return 1;
        }
    }
    else if(cmdArgs.Type == CmdLineArgs::CookType::Scene)
    {
        const Result<> result = CookScene(cmdArgs);
        if(!result)
        {
            Usage();
            return 1;
        }
    }

    return 0;
}