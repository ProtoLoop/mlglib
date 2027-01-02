#pragma once

#include <string>

/// Command line arguments for the cook tool.
struct CmdLineArgs
{
    enum class CookType
    {
        Invalid,
        Texture,
        Scene
    };
    CookType Type{ CookType::Invalid };
    const std::string InputFile;    // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    const std::string OutputDir;    // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)

    bool IsValid() const
    {
        return Type != CookType::Invalid && !InputFile.empty() && !OutputDir.empty();
    }
};