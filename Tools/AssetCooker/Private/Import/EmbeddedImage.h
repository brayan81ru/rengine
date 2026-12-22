#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace reality::cooker
{

// An image stored inside a model.
struct EmbeddedImage
{
    std::string reference; // "*N", as the materials name it.
    std::string name; // May be empty.
    std::vector<std::byte> data; // The image file.
};

} // namespace reality::cooker
