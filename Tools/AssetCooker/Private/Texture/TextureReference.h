#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace reality::cooker
{

// The path of a texture as a model writes it, which is untrusted.
class TextureReference
{
public:
    // Relative to the source directory, with '/'. The reference is relative to the directory of the
    // model, percent encoded if it is a URI (glTF). Empty if it is absolute or leaves the directory.
    static std::optional<std::string> Resolve(std::string_view modelPath, std::string_view reference, bool isUri);
};

} // namespace reality::cooker
