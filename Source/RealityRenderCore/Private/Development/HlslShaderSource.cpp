#include <RealityRenderCore/Development/HlslShaderSource.h>

#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

namespace reality::rendercore
{

HlslShaderSource::HlslShaderSource(const IShaderSource& compiled, const HlslCompiler& compiler)
    : m_compiled(compiled)
    , m_compiler(compiler)
{
}

void HlslShaderSource::Invalidate(std::string_view path)
{
    const std::scoped_lock lock(m_mutex);
    m_invalidPaths.emplace(path);
}

void HlslShaderSource::InvalidateAll()
{
    const std::scoped_lock lock(m_mutex);
    m_isAllInvalid = true;
}

bool HlslShaderSource::Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const
{
    bool isInvalid = false;
    {
        const std::scoped_lock lock(m_mutex);
        isInvalid = m_isAllInvalid || m_invalidPaths.contains(key.path);
    }
    return isInvalid ? m_compiler.Compile(key, spirv, error) : m_compiled.Load(key, spirv, error);
}

} // namespace reality::rendercore
