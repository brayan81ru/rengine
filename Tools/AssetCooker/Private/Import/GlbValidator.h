#pragma once

#include <cstddef>
#include <span>
#include <string>

namespace reality::cooker
{

// Checks a GLB before Assimp reads it: chunk sizes, every offset and size of buffer views and
// accessors, index values and the node tree. Assimp drops some bad data silently and trusts other.
// It also refuses what the cooker does not support yet: external buffers, sparse accessors, points and
// lines, and required extensions that change the meaning of the data.
// Source: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#glb-file-format-specification
class GlbValidator
{
public:
    // False, with the reason in error.
    static bool Validate(std::span<const std::byte> file, std::string& error);
};

} // namespace reality::cooker
