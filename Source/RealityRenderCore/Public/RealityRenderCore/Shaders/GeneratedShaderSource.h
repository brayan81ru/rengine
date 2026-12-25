#pragma once

#include <RealityRenderCore/Shaders/IShaderSource.h>

#include <cstddef>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reality::rendercore
{

struct ShaderKey;

// Shaders that arrive with the assets, already compiled, such as those of the material graphs. The others are asked to the
// next source: the files of the build, or the compiler of development.
//
//   ShaderDirectory directory(...);
//   GeneratedShaderSource generated(directory, "Generated/");
//   ShaderLibrary library(device, generated);
//
// A path stands for its code: it includes its hash. So nothing is ever replaced, and Reload has nothing new to give.
//
// Ownership: the application, before the ShaderLibrary, which it outlives. next must outlive it.
// Threads: safe from any thread, several at once. The Render Thread adds; the workers that create pipelines load.
class GeneratedShaderSource final : public IShaderSource
{
public:
    // pathPrefix: of the paths that are only looked for here. They never reach next.
    GeneratedShaderSource(const IShaderSource& next, std::string pathPrefix);

    // Before anybody asks for the key, because ShaderLibrary remembers the failures. The path must have the prefix
    // (asserted). Again with the same key: nothing.
    void Add(const ShaderKey& key, std::vector<std::byte> spirv);

    // All the entry points of a path. When no pipeline uses them any more (Ticket 8.3e).
    void Remove(std::string_view path);

    [[nodiscard]] bool Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const override;

    std::size_t GetByteSize() const; // Of the code that it has. For the statistics.

private:
    struct Entry
    {
        std::string path{};
        std::vector<std::byte> spirv{};
    };

    const IShaderSource& m_next;
    std::string m_pathPrefix;
    mutable std::shared_mutex m_mutex; // Protects m_entries.
    std::unordered_map<std::string, Entry> m_entries; // By ShaderKey::ToString.
};

} // namespace reality::rendercore
