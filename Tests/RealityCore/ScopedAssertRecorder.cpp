#include "ScopedAssertRecorder.h"

using namespace reality::core;

namespace
{

std::size_t g_count = 0;

AssertAction Count(const AssertInfo&)
{
    ++g_count;
    return AssertAction::Continue;
}

} // namespace

ScopedAssertRecorder::ScopedAssertRecorder() noexcept
    : m_previous(Assert::SetHandler(&Count))
{
    g_count = 0;
}

ScopedAssertRecorder::~ScopedAssertRecorder()
{
    Assert::SetHandler(m_previous);
}

std::size_t ScopedAssertRecorder::GetCount() const noexcept
{
    return g_count;
}
