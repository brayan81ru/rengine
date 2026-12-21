#pragma once

#include <RealityCore/Assert/Assert.h>

#include <cstddef>

// While alive, failed asserts are counted and execution continues. One at a time.
class ScopedAssertRecorder
{
public:
    ScopedAssertRecorder() noexcept;
    ~ScopedAssertRecorder();

    ScopedAssertRecorder(const ScopedAssertRecorder&) = delete;
    ScopedAssertRecorder& operator=(const ScopedAssertRecorder&) = delete;

    std::size_t GetCount() const noexcept;

private:
    reality::core::Assert::Handler m_previous = nullptr;
};
