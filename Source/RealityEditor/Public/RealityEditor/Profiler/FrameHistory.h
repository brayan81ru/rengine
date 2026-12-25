#pragma once

#include <array>
#include <cstddef>

namespace reality::editor
{

// The last values of a time, for a graph: a ring that never allocates.
//
// A value type. Threads: the Game Thread.
class FrameHistory
{
public:
    static constexpr std::size_t kCapacity = 240; // Two seconds at 120 fps.

    void Add(float milliseconds) noexcept; // Forgets the oldest one if it is full.
    void Clear() noexcept;

    std::size_t GetCount() const noexcept { return m_count; }
    float Get(std::size_t index) const noexcept; // 0: the oldest one. Below GetCount (asserted).

    // Of what there is; 0 if empty.
    float GetLast() const noexcept;
    float GetAverage() const noexcept;
    float GetMax() const noexcept;

private:
    std::array<float, kCapacity> m_values{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

} // namespace reality::editor
