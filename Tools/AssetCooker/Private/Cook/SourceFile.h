#pragma once

#include <Import/SourceFormat.h>

#include <string>

namespace reality::cooker
{

// A model to cook.
struct SourceFile
{
    std::string relativePath; // From the source directory, UTF-8 with '/', such as "Props/Box.glb".
    SourceFormat format = SourceFormat::Glb;
};

} // namespace reality::cooker
