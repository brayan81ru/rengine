#pragma once

#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

class IShaderSource;
struct Shader;

// Loads each compiled shader once, with its reflection.
//
// Ownership: whoever renders; one is enough. Shaders are shared with whoever asked for them, and kept until
// they are replaced by Reload or the library is destroyed.
// Lifetime: the Device and the source must outlive it. The Device must also outlive the shaders.
// Threads: safe from any thread. Get and Reload may block reading a file, so they are not for every frame.
// Different shaders load in parallel: the lock is not held while loading.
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

    // Asks the source for the shader again, and replaces the one that Get returns. Those already given do not
    // change: tell PipelineLibrary::Recreate afterwards.
    //
    // false, with the reason logged every time, if there is no usable new one: the old one stays. The same key
    // must not be reloaded by two threads at once.
    bool Reload(const ShaderKey& key);

    // Every key that was ever asked for, without repetitions, also those that failed or are being loaded right
    // now. A key is here before its source is read: whoever changes the source and then reloads these keys
    // leaves no old version behind. For that, a Get that ends after a Reload of its key must not replace it.
    std::vector<ShaderKey> GetKeys() const;

private:
    rhi::Device& m_device;
    const IShaderSource& m_source;
    mutable std::mutex m_mutex; // Protects m_shaders and m_keys.
    std::unordered_map<std::string, std::shared_ptr<const Shader>> m_shaders; // By ToString and stage. Null: it failed.
    std::vector<ShaderKey> m_keys;
};

} // namespace reality::rendercore
