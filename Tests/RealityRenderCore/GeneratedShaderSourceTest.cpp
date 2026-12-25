#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace reality::rendercore;

namespace
{

class FakeSource final : public IShaderSource
{
public:
    bool Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string&) const override
    {
        ++loads;
        spirv.assign(key.path.size(), std::byte{1});
        return true;
    }

    mutable std::atomic<int> loads{0};
};

ShaderKey MakeKey(const std::string& path, const char* entry = "gbufferPS")
{
    return {path, entry, nvrhi::ShaderType::Pixel, {}};
}

} // namespace

TEST_CASE("GeneratedShaderSource: its paths never reach the next source, and the others always do")
{
    const FakeSource next;
    GeneratedShaderSource source(next, "Generated/");
    std::vector<std::byte> spirv;
    std::string error;
    CHECK_FALSE(source.Load(MakeKey("Generated/a"), spirv, error));
    CHECK_FALSE(error.empty());
    CHECK(next.loads == 0);
    CHECK(source.Load(MakeKey("Core"), spirv, error));
    CHECK(spirv.size() == 4);
    CHECK(next.loads == 1);

    source.Add(MakeKey("Generated/a"), std::vector<std::byte>(8, std::byte{2}));
    source.Add(MakeKey("Generated/a"), std::vector<std::byte>(12, std::byte{3})); // The first one stays.
    source.Add(MakeKey("Generated/a", "maskedPS"), std::vector<std::byte>(4));
    source.Add(MakeKey("Generated/b"), std::vector<std::byte>(16));
    CHECK(source.GetByteSize() == 28);
    REQUIRE(source.Load(MakeKey("Generated/a"), spirv, error));
    CHECK(spirv == std::vector<std::byte>(8, std::byte{2}));

    source.Remove("Generated/a");
    CHECK(source.GetByteSize() == 16);
    CHECK_FALSE(source.Load(MakeKey("Generated/a", "maskedPS"), spirv, error));
    CHECK(source.Load(MakeKey("Generated/b"), spirv, error));
}

TEST_CASE("GeneratedShaderSource: it is read by several threads while another one adds")
{
    constexpr int kCount = 200;
    const FakeSource next;
    GeneratedShaderSource source(next, "Generated/");
    std::atomic<int> added{0};
    std::atomic<int> wrong{0};
    std::vector<std::thread> readers;
    for (int i = 0; i < 4; ++i)
    {
        readers.emplace_back([&] {
            std::vector<std::byte> spirv;
            std::string error;
            for (int seen = 0; seen < kCount; seen = added.load())
            {
                if (seen != 0
                    && (!source.Load(MakeKey("Generated/" + std::to_string(seen - 1)), spirv, error)
                        || spirv.size() != static_cast<std::size_t>(seen)))
                {
                    ++wrong;
                }
            }
        });
    }
    for (int i = 0; i < kCount; ++i)
    {
        source.Add(MakeKey("Generated/" + std::to_string(i)), std::vector<std::byte>(static_cast<std::size_t>(i) + 1));
        ++added;
    }
    for (std::thread& reader : readers)
    {
        reader.join();
    }
    CHECK(wrong == 0);
}
