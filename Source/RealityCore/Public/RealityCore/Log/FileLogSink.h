#pragma once

#include <RealityCore/Log/ILogSink.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace reality::core
{

// Writes UTF-8 lines to a file, truncating it on creation. The parent directory must exist.
class FileLogSink final : public ILogSink
{
public:
    explicit FileLogSink(const std::filesystem::path& path);

    bool IsOpen() const;

    void Write(const LogRecord& record) override;
    void Flush() override;

private:
    std::ofstream m_stream;
    std::string m_line;
};

} // namespace reality::core
