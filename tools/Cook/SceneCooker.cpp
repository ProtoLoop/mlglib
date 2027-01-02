#include "SceneCooker.h"

#include "Defer.h"
#include "GltfLoader.h"
#include "ResourceBundle.h"
#include "TextureCooker.h"
#include "ThreadPool.h"
#include "Timer.h"

#include <fstream>
#include <latch>
#include <unordered_set>

namespace
{

/// Parameters for a worker that cooks a texture.
struct TextureWorkerParams
{
    TextureCookParams Params;
    std::latch* Latch{ nullptr };
    Result<> Result;
};

std::unordered_set<std::filesystem::path>
CollectTexturePaths(const std::span<const ModelDef> modelDefs)
{
    std::unordered_set<std::filesystem::path> texturePaths;
    for(const ModelDef& modelDef : modelDefs)
    {
        for(const MeshDef& meshDef : modelDef.MeshDefs)
        {
            if(meshDef.MaterialDef.BaseTexturePath.empty())
            {
                continue;
            }

            texturePaths.insert(std::string(meshDef.MaterialDef.BaseTexturePath));
        }
    }

    return texturePaths;
}

using ByteSpan = std::span<const std::byte>;

/// Worker function for cooking a texture in a background thread.
void
CookTextureWorker(void* arg)
{
    TextureWorkerParams* params = static_cast<TextureWorkerParams*>(arg);
    if(params)
    {
        params->Result = CookTexture(params->Params);

        params->Latch->count_down();
    }
}

/// Writes the byte spans in order to a file at the specified path.
Result<>
WriteFile(const std::filesystem::path& path, std::span<ByteSpan> byteSpans)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    MLG_CHECK(stream.is_open(), "Failed to open output file: {}", path.string());

    for(const ByteSpan byteSpan : byteSpans)
    {
        MLG_CHECK(
            byteSpan.size() <= static_cast<size_t>(std::numeric_limits<std::streamsize>::max()));

        const void* p = byteSpan.data();

        stream.write(static_cast<const char*>(p), static_cast<std::streamsize>(byteSpan.size()));

        MLG_CHECK(stream.good(), "Failed to write output file: {}", path.string());
    }

    stream.close();
    MLG_CHECK(!stream.fail(), "Failed to close output file: {}", path.string());

    return Result<>::Ok;
}

Result<>
WriteResourceBundle(const SceneCookParams& cookParams, const ResourceBundle& resourceBundle)
{
    std::filesystem::path outputFilePath = cookParams.OutputDir / cookParams.InputFilePath.filename();
    outputFilePath.replace_extension(".bin");

    ByteSpan byteSpans[] = { resourceBundle.GetBuffer() };
    MLG_CHECK(WriteFile(outputFilePath, byteSpans));

    MLG_INFO("Wrote resource bundle: {}", outputFilePath.string());

    return Result<>::Ok;
}

} // namespace

/// Creates a CookDirs instance from command line arguments.
Result<SceneCookParams>
SceneCookParams::FromArgs(const CmdLineArgs& args)
{
    MLG_CHECK(args.IsValid(), "Invalid command line arguments");

    const std::filesystem::path outDir = args.OutputDir;

    MLG_CHECK(!outDir.empty(), "Output directory is not specified");

    std::error_code ec;

    const std::filesystem::file_status outDirStatus = std::filesystem::status(outDir, ec);

    MLG_CHECK(!ec, "Failed to get status of output directory: {} - {}", outDir.string(), ec.message());;

    MLG_CHECK(std::filesystem::exists(outDirStatus),
        "Output directory does not exist: {}",
        outDir.string());

    MLG_CHECK(std::filesystem::is_directory(outDirStatus),
        "Output path is not a directory: {}",
        outDir.string());

    return SceneCookParams //
        {
            .InputFilePath = args.InputFile,
            .OutputDir = outDir,
        };
}

Result<>
CookScene(const SceneCookParams& cookParams)
{
    Timer timer;
    timer.Start();

    MLG_TRY_ASSIGN(auto sceneDef, GltfLoader::Load(cookParams.InputFilePath.string()));

    const std::unordered_set<std::filesystem::path> texturePaths =
        CollectTexturePaths(sceneDef.ModelDefs);

    std::vector<TextureWorkerParams> textureWorkerParams;
    textureWorkerParams.reserve(texturePaths.size());

    ThreadPool threadPool;

    // Initialize a latch to wait for texture cooking tasks to complete.
    std::latch cookTextureLatch(static_cast<int>(texturePaths.size()));

    MLG_DEFER
    {
        // In case of early exit due to error wait for all texture cooking tasks to complete before
        // exiting the scope.
        cookTextureLatch.wait();
    };

    const std::filesystem::path inDir = cookParams.InputFilePath.parent_path();

    for(const auto& inTexPath : texturePaths)
    {
        const TextureWorkerParams tmpParams //
            {
                // Input texture paths are relative to the input directory.
                // E.g. if the gltf file is foo/bar/baz.gltf, then the textures are expected to
                // be relative to foo/bar.
                .Params //
                {
                    .SrcFilePath = inDir / inTexPath,
                    .DstDirPath = cookParams.OutputDir / inTexPath.parent_path(),
                },
                .Latch = &cookTextureLatch,
            };

        TextureWorkerParams& params = textureWorkerParams.emplace_back(tmpParams);

        // CookTextureWorker(&params);

        if(!threadPool.Enqueue(CookTextureWorker, &params))
        {
            params.Result = Result<>::Error;
            params.Latch->count_down();
        }
    }

    // Wait for completion
    cookTextureLatch.wait();

    Result<> cookTexResult = Result<>::Ok;

    for(const TextureWorkerParams& params : textureWorkerParams)
    {
        if(!params.Result)
        {
            cookTexResult = params.Result;
            break;
        }
    }

    MLG_CHECK(cookTexResult, "One or more texture cooking tasks failed");

    ResourceBundleBuilder builder;

    MLG_TRY_ASSIGN(auto bundle, builder.Build(sceneDef));

    MLG_CHECK(WriteResourceBundle(cookParams, bundle));

    timer.Stop();
    MLG_INFO("Cook completed in {} ms", std::trunc(timer.GetElapsedSeconds() * 1000));

    return Result<>::Ok;
}