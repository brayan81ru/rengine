#include <RealityRenderCore/Shaders/ShaderKey.h>

namespace reality::rendercore
{

std::string ShaderKey::ToString() const
{
    std::string text = path + '.' + entry;
    if (!permutation.IsEmpty())
    {
        text += '.';
        text += permutation.ToString();
    }
    return text;
}

} // namespace reality::rendercore
