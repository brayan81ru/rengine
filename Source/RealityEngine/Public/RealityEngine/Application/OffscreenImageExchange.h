#pragma once

#include <RealityEngine/Application/OffscreenImage.h>

#include <mutex>
#include <optional>
#include <utility>

namespace reality::engine
{

// Takes the last OffscreenImage from the Render Thread to the Game Thread, as FrameStatsExchange does with the statistics.
// One is enough: only one request is drawn at a time.
//
// Ownership: ApplicationHost. It must outlive the RenderThread.
// Threads: Publish on the Render Thread, Take on the Game Thread. The lock only covers a move.
class OffscreenImageExchange
{
public:
    OffscreenImageExchange() = default;

    OffscreenImageExchange(const OffscreenImageExchange&) = delete;
    OffscreenImageExchange& operator=(const OffscreenImageExchange&) = delete;

    // Replaces the previous one, whether it was taken or not.
    void Publish(OffscreenImage image)
    {
        const std::lock_guard lock(m_mutex);
        m_image = std::move(image);
    }

    // Once each image. It may be of a request that was abandoned: compare OffscreenImage::m_request.
    [[nodiscard]] std::optional<OffscreenImage> Take()
    {
        const std::lock_guard lock(m_mutex);
        return std::exchange(m_image, std::nullopt);
    }

private:
    std::mutex m_mutex;
    std::optional<OffscreenImage> m_image;
};

} // namespace reality::engine
