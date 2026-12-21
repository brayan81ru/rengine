#pragma once

#include <RealityCore/Log/ILogSink.h>

#include <string>

namespace reality::core
{

// Writes UTF-8 lines to stderr.
class ConsoleLogSink final : public ILogSink
{
public:
    ConsoleLogSink();

    void Write(const LogRecord& record) override;
    void Flush() override;

private:
    std::string m_line;
};

} // namespace reality::core
