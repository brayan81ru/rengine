#include "FakeAssetSource.h"

#include "AssetImage.h"

#include <algorithm>
#include <utility>

using reality::core::AssetBuffer;
using reality::core::AssetId;
using reality::core::AssetInfo;
using reality::core::AssetLoadError;

AssetId FakeAssetSource::Add(Asset asset)
{
    const AssetId id = AssetId::FromPath(asset.path);
    m_assets[id] = std::move(asset);
    return id;
}

void FakeAssetSource::CloseGate()
{
    const std::lock_guard lock(m_mutex);
    m_isClosed = true;
}

void FakeAssetSource::OpenGate()
{
    {
        const std::lock_guard lock(m_mutex);
        m_isClosed = false;
    }
    m_changed.notify_all();
}

void FakeAssetSource::WaitForReads(std::size_t count) const
{
    std::unique_lock lock(m_mutex);
    m_changed.wait(lock, [this, count] { return m_reads.size() >= count; });
}

std::size_t FakeAssetSource::GetReadCount(AssetId id) const
{
    const std::lock_guard lock(m_mutex);
    return static_cast<std::size_t>(std::count(m_reads.begin(), m_reads.end(), id));
}

std::size_t FakeAssetSource::GetReadCount() const
{
    const std::lock_guard lock(m_mutex);
    return m_reads.size();
}

std::optional<AssetInfo> FakeAssetSource::Find(AssetId id) const noexcept
{
    const auto found = m_assets.find(id);
    if (found == m_assets.end())
    {
        return std::nullopt;
    }
    const Asset& asset = found->second;
    const std::uint64_t size = asset.reportedSize != 0 ? asset.reportedSize : asset.bytes.size();
    return AssetInfo{asset.type, size, asset.path, {}};
}

AssetLoadError FakeAssetSource::Read(AssetId id, AssetBuffer& file) const noexcept
{
    {
        std::unique_lock lock(m_mutex);
        m_reads.push_back(id);
        m_changed.notify_all();
        m_changed.wait(lock, [this] { return !m_isClosed; });
    }
    const auto found = m_assets.find(id);
    if (found == m_assets.end())
    {
        return AssetLoadError::NotFound;
    }
    if (found->second.readError != AssetLoadError::None)
    {
        return found->second.readError;
    }
    file = AssetImage::ToBuffer(found->second.bytes);
    return AssetLoadError::None;
}
