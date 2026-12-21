#pragma once

#include <RealityCore/Log/LogRecord.h>

namespace reality::core
{

// Destination of log records.
// Logger serializes all calls, so a sink registered in one Logger needs no locking of its own.
// A sink must not add, remove or replace sinks; messages it logs go straight to stderr.
class ILogSink
{
public:
    virtual ~ILogSink() = default;

    virtual void Write(const LogRecord& record) = 0;
    virtual void Flush() = 0;
};

} // namespace reality::core
