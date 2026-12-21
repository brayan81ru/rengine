#include "ScopedLogSink.h"

#include <utility>

ScopedLogSink::ScopedLogSink(std::shared_ptr<reality::core::ILogSink> sink)
    : m_previous(reality::core::Logger::Get().SetSinks({std::move(sink)}))
{
}

ScopedLogSink::~ScopedLogSink()
{
    reality::core::Logger::Get().SetSinks(std::move(m_previous));
}
