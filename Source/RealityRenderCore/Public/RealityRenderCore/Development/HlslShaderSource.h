#pragma once

#include <RealityRenderCore/Shaders/IShaderSource.h>

#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>

#if REALITY_SHIPPING
#error "RealityRenderCore/Development does not exist in Shipping"
#endif

namespace reality::rendercore
{

class HlslCompiler;

// The shaders of the build, except those whose HLSL has changed since then, which it compiles.
//
// It only compiles what was invalidated. In particular, a shader that the build does not have is an error here
// too, and not something that works until Shipping. Nothing is saved: run the build to keep the changes, or the
// next start uses the old ones.
//
// Lifetime: both references must outlive it.
// Threads: safe from any thread.
class HlslShaderSource final : public IShaderSource
{
public:
    // compiled: normally a ShaderDirectory.
    HlslShaderSource(const IShaderSource& compiled, const HlslCompiler& compiler);

    // From now on, the shaders of this file are compiled. path as in ShaderKey::path.
    void Invalidate(std::string_view path);

    // The same for all, after a change of a file that others include.
    void InvalidateAll();

    bool Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const override;

private:
    const IShaderSource& m_compiled;
    const HlslCompiler& m_compiler;
    mutable std::mutex m_mutex; // Protects the rest. Not held while loading or compiling.
    std::unordered_set<std::string> m_invalidPaths;
    bool m_isAllInvalid = false;
};

} // namespace reality::rendercore
