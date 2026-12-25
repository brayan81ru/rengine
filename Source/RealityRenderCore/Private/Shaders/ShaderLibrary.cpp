#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include "RenderCoreLogCategories.h"
#include "Shaders/SpirvReflector.h"

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/Shaders/IShaderSource.h>
#include <RealityRenderCore/Shaders/Shader.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

// nullptr, with the reason in error, if there is no usable shader.
std::shared_ptr<const Shader> Load(nvrhi::IDevice& device, const IShaderSource& source, const ShaderKey& key,
                                   std::string& error)
{
    std::vector<std::byte> spirv;
    if (!source.Load(key, spirv, error))
    {
        return nullptr;
    }
    std::optional<ShaderReflection> reflection = SpirvReflector::Reflect(spirv, error);
    if (!reflection)
    {
        return nullptr;
    }
    if (reflection->entry != key.entry)
    {
        error = "its entry point is \"" + reflection->entry + "\", not \"" + key.entry + "\"";
        return nullptr;
    }
    if (reflection->stage != key.stage)
    {
        error = "its entry point is of another stage than the requested one";
        return nullptr;
    }
    const nvrhi::ShaderHandle handle = device.createShader(
        nvrhi::ShaderDesc().setShaderType(key.stage).setEntryName(key.entry).setDebugName(key.ToString()),
        spirv.data(), spirv.size());
    if (!handle)
    {
        error = "the device could not create it";
        return nullptr;
    }
    return std::make_shared<const Shader>(
        Shader{handle, std::move(*reflection), core::Fnv1a64::Hash(std::span<const std::byte>(spirv))});
}

// The stage is not in the text of the key, but a request with a wrong one must not hide the right one.
std::string CacheKey(const ShaderKey& key)
{
    return key.ToString() + '#' + std::to_string(static_cast<unsigned>(key.stage));
}

// Load without exceptions.
std::shared_ptr<const Shader> TryLoad(rhi::Device& device, const IShaderSource& source, const ShaderKey& key,
                                      std::string& error)
{
    try
    {
        return Load(device.GetNvrhi(), source, key, error);
    }
    catch (const std::exception& exception)
    {
        error = exception.what();
        return nullptr;
    }
}

} // namespace

ShaderLibrary::ShaderLibrary(rhi::Device& device, const IShaderSource& source)
    : m_device(device)
    , m_source(source)
{
}

std::shared_ptr<const Shader> ShaderLibrary::Get(const ShaderKey& key)
{
    const std::string cacheKey = CacheKey(key);
    {
        const std::scoped_lock lock(m_mutex);
        if (const auto found = m_shaders.find(cacheKey); found != m_shaders.end())
        {
            return found->second;
        }
        // Before reading the source, see GetKeys.
        if (std::find(m_keys.begin(), m_keys.end(), key) == m_keys.end())
        {
            m_keys.push_back(key);
        }
    }

    std::string error;
    const std::shared_ptr<const Shader> shader = TryLoad(m_device, m_source, key, error);

    const std::scoped_lock lock(m_mutex);
    // Another thread may have loaded it meanwhile: the first one wins, and only it logs.
    const auto [entry, isNew] = m_shaders.try_emplace(cacheKey, shader);
    if (isNew && !shader)
    {
        REALITY_LOG(LogRenderCore, Error, "The shader {} cannot be used: {}", key.ToString(), error);
    }
    return entry->second;
}

bool ShaderLibrary::Reload(const ShaderKey& key)
{
    const std::string cacheKey = CacheKey(key);
    {
        const std::scoped_lock lock(m_mutex);
        if (std::find(m_keys.begin(), m_keys.end(), key) == m_keys.end())
        {
            m_keys.push_back(key);
        }
    }

    std::string error;
    const std::shared_ptr<const Shader> shader = TryLoad(m_device, m_source, key, error);
    if (!shader)
    {
        REALITY_LOG(LogRenderCore, Error, "The shader {} cannot be reloaded: {}", key.ToString(), error);
        return false;
    }
    const std::scoped_lock lock(m_mutex);
    m_shaders.insert_or_assign(cacheKey, shader);
    return true;
}

std::vector<ShaderKey> ShaderLibrary::GetKeys() const
{
    const std::scoped_lock lock(m_mutex);
    return m_keys;
}

} // namespace reality::rendercore
