#include <RealityCore/Tween/TweenPlayer.h>

#include <RealityCore/Assert/Assert.h>

#include "Tween/TweenPlayerImpl.h"

#include <cmath>
#include <utility>

namespace reality::core
{
namespace
{

bool IsValidSpeed(double speed) noexcept
{
    return std::isfinite(speed) && speed > 0.0;
}

// Keeps the count of calls that advance sequences, also if a function of the user throws.
class DepthScope
{
public:
    explicit DepthScope(int& depth) noexcept
        : m_depth(depth)
    {
        ++m_depth;
    }
    ~DepthScope() { --m_depth; }

    DepthScope(const DepthScope&) = delete;
    DepthScope& operator=(const DepthScope&) = delete;

private:
    int& m_depth;
};

} // namespace

TweenPlayer::TweenPlayer()
    : m_impl(std::make_unique<Impl>())
{
}

TweenPlayer::~TweenPlayer()
{
    CancelAll();
}

TweenHandle TweenPlayer::Play(TweenSequence sequence, TweenPlayback playback)
{
    const bool isValid = IsValidSpeed(playback.m_speed) && std::isfinite(playback.m_delay) && playback.m_delay >= 0.0
        && (playback.m_loopCount != TweenPlayback::kInfiniteLoops || sequence.GetDuration() > 0.0);
    if (!isValid)
    {
        REALITY_ASSERT_MSG(isValid, "Invalid tween playback");
        return {};
    }
    return m_impl->Add(std::move(sequence), std::move(playback));
}

void TweenPlayer::Update(double deltaSeconds)
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0 || m_impl->m_depth > 0)
    {
        REALITY_ASSERT_MSG(std::isfinite(deltaSeconds) && deltaSeconds >= 0.0, "Invalid time for a tween update");
        REALITY_ASSERT_MSG(m_impl->m_depth == 0, "TweenPlayer::Update cannot be called from a tween");
        return;
    }

    {
        const DepthScope scope(m_impl->m_depth);
        // Those played during this update start in the next one. None is removed until it ends.
        const std::size_t count = m_impl->m_entries.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            Impl::Entry& entry = *m_impl->m_entries[i];
            if (entry.m_isDead || entry.m_isPaused)
            {
                continue;
            }
            double seconds = deltaSeconds;
            if (entry.m_delay > 0.0)
            {
                if (seconds < entry.m_delay)
                {
                    entry.m_delay -= seconds;
                    continue;
                }
                seconds -= entry.m_delay;
                entry.m_delay = 0.0;
            }
            m_impl->Advance(entry, seconds);
        }
    }
    m_impl->Purge();
}

bool TweenPlayer::Cancel(TweenHandle handle)
{
    Impl::Entry* const entry = m_impl->Find(handle);
    if (entry == nullptr)
    {
        return false;
    }
    m_impl->Retire(*entry);
    m_impl->Purge();
    return true;
}

bool TweenPlayer::Complete(TweenHandle handle)
{
    Impl::Entry* const entry = m_impl->Find(handle);
    if (entry == nullptr)
    {
        return false;
    }
    entry->m_mustComplete = true;
    entry->m_delay = 0.0;
    // If it is advancing, it is a function of its own that asks: it goes on to the end when that one returns.
    if (!entry->m_isAdvancing)
    {
        {
            const DepthScope scope(m_impl->m_depth);
            m_impl->Advance(*entry, 0.0);
        }
        m_impl->Purge();
    }
    return true;
}

bool TweenPlayer::SetPaused(TweenHandle handle, bool isPaused)
{
    Impl::Entry* const entry = m_impl->Find(handle);
    if (entry == nullptr)
    {
        return false;
    }
    entry->m_isPaused = isPaused;
    return true;
}

bool TweenPlayer::SetSpeed(TweenHandle handle, double speed)
{
    Impl::Entry* const entry = m_impl->Find(handle);
    if (entry == nullptr || !IsValidSpeed(speed))
    {
        REALITY_ASSERT_MSG(IsValidSpeed(speed), "The speed of a tween must be greater than 0");
        return false;
    }
    entry->m_playback.m_speed = speed;
    return true;
}

bool TweenPlayer::IsPlaying(TweenHandle handle) const noexcept
{
    return m_impl->Find(handle) != nullptr;
}

void TweenPlayer::CancelAll()
{
    for (const auto& entry : m_impl->m_entries)
    {
        if (entry)
        {
            m_impl->Retire(*entry);
        }
    }
    m_impl->Purge();
}

std::size_t TweenPlayer::GetCount() const noexcept
{
    return m_impl->m_aliveCount;
}

} // namespace reality::core
