#include "Serialization/UnknownValues.h"

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveElements.h>

#include <cstring>
#include <span>

namespace reality::engine
{

namespace
{

// For the ids, which are a struct with one integer.
template <class T>
void ForEach(const core::TypeRegistry& types, std::span<std::byte> archive, const std::function<void(T&)>& function)
{
    static_cast<void>(core::ArchiveElements::ForEachValue(archive, types.Find<T>()->m_id,
                                                          [&function](std::span<std::byte> bytes)
                                                          {
                                                              T value{};
                                                              if (bytes.size() != sizeof(value.m_value))
                                                              {
                                                                  return;
                                                              }
                                                              std::memcpy(&value.m_value, bytes.data(), bytes.size());
                                                              function(value);
                                                              std::memcpy(bytes.data(), &value.m_value, bytes.size());
                                                          }));
}

} // namespace

void UnknownValues::ForEachId(const core::TypeRegistry& types, std::vector<std::uint8_t>& archive,
                              const std::function<void(SceneEntityId&)>& function)
{
    ForEach<SceneEntityId>(types, std::as_writable_bytes(std::span(archive)), function);
}

void UnknownValues::CollectAssets(const core::TypeRegistry& types, const std::vector<std::uint8_t>& archive,
                                  std::vector<core::AssetId>& assets)
{
    std::vector<std::uint8_t> copy = archive; // ForEachValue takes what it may change.
    ForEach<core::AssetId>(types, std::as_writable_bytes(std::span(copy)),
                           [&assets](core::AssetId& asset) { assets.push_back(asset); });
}

} // namespace reality::engine
