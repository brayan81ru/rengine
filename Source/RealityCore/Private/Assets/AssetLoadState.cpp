#include <RealityCore/Assets/AssetLoadState.h>

#include <utility>

namespace reality::core
{

void AssetLoadState::Open(AssetBuffer file) noexcept
{
    m_file = std::move(file);
    const AssetReadResult result = OpenView(m_file.GetBytes());
    if (result != AssetReadResult::Success)
    {
        m_file = AssetBuffer();
        Fail(ToAssetLoadError(result));
        return;
    }
    m_status.store(AssetLoadStatus::Ready, std::memory_order_release);
}

void AssetLoadState::Fail(AssetLoadError error) noexcept
{
    m_error = error;
    m_status.store(AssetLoadStatus::Failed, std::memory_order_release);
}

} // namespace reality::core
