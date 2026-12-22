#pragma once

#include <RealityCore/Assets/IAssetSource.h>
#include <RealityCore/Formats/AssetType.h>

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

// Assets in memory, with reads that can be held to order the events of a test.
class FakeAssetSource final : public reality::core::IAssetSource
{
public:
    struct Asset
    {
        std::string path;
        reality::core::AssetType type = reality::core::AssetType::Unknown;
        std::vector<std::byte> bytes;
        std::uint64_t reportedSize = 0; // Zero: that of bytes.
        reality::core::AssetLoadError readError = reality::core::AssetLoadError::None;
    };

    // Before the source is used.
    reality::core::AssetId Add(Asset asset);

    // While closed, Read waits.
    void CloseGate();
    void OpenGate();
    // Returns once that many calls to Read have started.
    void WaitForReads(std::size_t count) const;
    // Of one asset, or of all of them.
    std::size_t GetReadCount(reality::core::AssetId id) const;
    std::size_t GetReadCount() const;

    std::optional<reality::core::AssetInfo> Find(reality::core::AssetId id) const noexcept override;
    reality::core::AssetLoadError Read(reality::core::AssetId id,
                                       reality::core::AssetBuffer& file) const noexcept override;

private:
    std::map<reality::core::AssetId, Asset> m_assets;
    mutable std::mutex m_mutex; // Of the members below.
    mutable std::condition_variable m_changed;
    mutable std::vector<reality::core::AssetId> m_reads;
    bool m_isClosed = false;
};
