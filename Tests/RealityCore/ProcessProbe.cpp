// A program for the tests of PlatformProcess to run.
#include <RealityCore/Platform/PlatformCommandLine.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main()
{
#ifdef _WIN32
    // Without it, '\n' is written as two bytes.
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#endif
    const std::optional<std::vector<std::string>> arguments =
        reality::core::PlatformCommandLine::GetArguments();
    if (!arguments || arguments->empty())
    {
        return 100;
    }
    const std::string& mode = arguments->front();
    const int value = arguments->size() > 1 && mode != "echo" ? std::stoi((*arguments)[1]) : 0;
    if (mode == "echo")
    {
        // With the length in front, so that nothing in an argument is taken for a separator.
        for (std::size_t i = 1; i < arguments->size(); ++i)
        {
            const std::string& argument = (*arguments)[i];
            std::printf("%zu:", argument.size());
            std::fwrite(argument.data(), 1, argument.size(), stdout);
        }
        return 0;
    }
    if (mode == "large")
    {
        // Half to each stream, in pieces.
        const std::string piece(1000, 'x');
        for (std::size_t written = 0; written < static_cast<std::size_t>(value); written += piece.size())
        {
            std::FILE* const stream = (written / piece.size()) % 2 == 0 ? stdout : stderr;
            std::fwrite(piece.data(), 1, std::min(piece.size(), static_cast<std::size_t>(value) - written), stream);
        }
        return 0;
    }
    if (mode == "sleep")
    {
        std::fputs("started", stdout);
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(value));
        return 0;
    }
    if (mode == "lines")
    {
        std::fputs("first\n", stdout);
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(value));
        std::fputs("last", stdout);
        return 0;
    }
    if (mode == "exit")
    {
        return value;
    }
    if (mode == "crash")
    {
        std::fputs("crashing", stdout);
        std::fflush(stdout);
        std::raise(SIGSEGV);
        return 0;
    }
    if (mode == "stdin")
    {
        std::printf("%d", std::getchar());
        return 0;
    }
    return 101;
}
