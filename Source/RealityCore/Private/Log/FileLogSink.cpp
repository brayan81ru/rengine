#include <RealityCore/Log/FileLogSink.h>

#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogFormatter.h>

namespace reality::core
{

FileLogSink::FileLogSink(const std::filesystem::path& path)
    : m_stream(path, std::ios::binary | std::ios::trunc)
{
    m_line.reserve(kLogStackBufferSize);
}

bool FileLogSink::IsOpen() const
{
    return m_stream.is_open();
}

void FileLogSink::Write(const LogRecord& record)
{
    m_line.clear();
    LogFormatter::AppendLine(record, m_line);
    m_stream.write(m_line.data(), static_cast<std::streamsize>(m_line.size()));
}

void FileLogSink::Flush()
{
    m_stream.flush();
}

} // namespace reality::core
