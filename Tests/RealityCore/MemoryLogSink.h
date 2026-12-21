#pragma once

#include <RealityCore/Log/ILogSink.h>

#include <cstdint>
#include <string>
#include <vector>

// Keeps every record it receives. Deliberately without locking: Logger must serialize the calls.
class MemoryLogSink final : public reality::core::ILogSink
{
public:
    struct Entry
    {
        reality::core::LogLevel m_level;
        std::string m_category;
        std::string m_message;
        std::uint32_t m_threadIndex;
        std::string m_file;
        std::uint32_t m_line;
        std::string m_function;
    };

    void Write(const reality::core::LogRecord& record) override;
    void Flush() override;

    std::vector<Entry> m_entries;
    int m_flushCount = 0;
};
