#include "MemoryLogSink.h"

void MemoryLogSink::Write(const reality::core::LogRecord& record)
{
    m_entries.push_back(Entry{record.m_level, std::string(record.m_category), std::string(record.m_message),
                              record.m_threadIndex});
}

void MemoryLogSink::Flush()
{
    ++m_flushCount;
}
