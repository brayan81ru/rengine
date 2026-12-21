#pragma once

#include <RealityCore/Log/Logger.h>

#include <memory>

// Makes one sink the only destination of the logger for the lifetime of the object.
class ScopedLogSink
{
public:
    explicit ScopedLogSink(std::shared_ptr<reality::core::ILogSink> sink);
    ~ScopedLogSink();

    ScopedLogSink(const ScopedLogSink&) = delete;
    ScopedLogSink& operator=(const ScopedLogSink&) = delete;

private:
    reality::core::Logger::SinkList m_previous;
};
