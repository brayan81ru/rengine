#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include "RenderCoreLogCategories.h"
#include "Shaders/SpirvReflector.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/Shaders/IShaderSource.h>
#include <RealityRenderCore/Shaders/Shader.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <cstddef>
#include <exception>
#include <optional>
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
    return std::make_shared<const Shader>(Shader{handle, std::move(*reflection)});
}

} // namespace

ShaderLibrary::ShaderLibrary(rhi::Device& device, const IShaderSource& source)
    : m_device(device)
    , m_source(source)
{
}

std::shared_ptr<const Shader> ShaderLibrary::Get(const ShaderKey& key)
{
    // The stage is not in the text of the key, but a request with a wrong one must not hide the right one.
    const std::string cacheKey = key.ToString() + '#' + std::to_string(static_cast<unsigned>(key.stage));
    {
        const std::scoped_lock lock(m_mutex);
        if (const auto found = m_shaders.find(cacheKey); found != m_shaders.end())
        {
            return found->second;
        }
    }

    std::string error;
    std::shared_ptr<const Shader> shader;
    try
    {
        shader = Load(m_device.GetNvrhi(), m_source, key, error);
    }
    catch (const std::exception& exception)
    {
        error = exception.what();
    }

    const std::scoped_lock lock(m_mutex);
    // Another thread may have loaded it meanwhile: the first one wins, and only it logs.
    const auto [entry, isNew] = m_shaders.try_emplace(cacheKey, shader);
    if (isNew && !shader)
    {
        REALITY_LOG(LogRenderCore, Error, "The shader {} cannot be used: {}", key.ToString(), error);
    }
    return entry->second;
}

} // namespace reality::rendercore
