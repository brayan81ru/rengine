#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

class IShaderSource;
struct Shader;
struct ShaderKey;

// Loads each compiled shader once, with its reflection.
//
// Ownership: whoever renders; one is enough. Shaders are shared with whoever asked for them, and kept until
// the library is destroyed.
// Lifetime: the Device and the source must outlive it. The Device must also outlive the shaders.
// Threads: Get is safe from any thread. It may block reading a file, so it is not for every frame. Different
// shaders load in parallel: the lock is not held while loading.
class ShaderLibrary
{
public:
    ShaderLibrary(rhi::Device& device, const IShaderSource& source);

    ShaderLibrary(const ShaderLibrary&) = delete;
    ShaderLibrary& operator=(const ShaderLibrary&) = delete;

    // nullptr if there is no usable shader. The reason is logged as an error with the text of the key, once:
    // the failure is remembered, and asking again neither reads the file nor logs. The reasons are:
    // - The source does not have it. There is no substitution by another variant.
    // - It is not SPIR-V, is damaged, or uses something that ShaderReflection cannot describe, such as
    //   combined image samplers.
    // - It does not have exactly one entry point, or its name or stage are not those of the key.
    // - The Device could not create it.
    std::shared_ptr<const Shader> Get(const ShaderKey& key);

private:
    rhi::Device& m_device;
    const IShaderSource& m_source;
    std::mutex m_mutex; // Protects m_shaders.
    std::unordered_map<std::string, std::shared_ptr<const Shader>> m_shaders; // By ToString and stage. Null: it failed.
};

} // namespace reality::rendercore
