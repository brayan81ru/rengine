#include "Shaders/SpirvStructureCheck.h"

#include <cstdint>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace reality::rendercore
{

namespace
{

// SPIR-V specification, sections 2.3 and 3.
constexpr std::uint32_t kMagic = 0x07230203;
constexpr std::size_t kHeaderWords = 5;
constexpr std::uint32_t kOpEntryPoint = 15;
constexpr std::uint32_t kOpFunction = 54;
constexpr std::uint32_t kOpFunctionEnd = 56;
constexpr std::uint32_t kOpFunctionCall = 57;

} // namespace

std::string SpirvStructureCheck::Check(std::span<const std::byte> spirv)
{
    if (spirv.size() < kHeaderWords * sizeof(std::uint32_t) || spirv.size() % sizeof(std::uint32_t) != 0)
    {
        return "it is not SPIR-V: wrong size";
    }
    std::vector<std::uint32_t> words(spirv.size() / sizeof(std::uint32_t));
    std::memcpy(words.data(), spirv.data(), spirv.size());
    if (words[0] != kMagic)
    {
        return "it is not SPIR-V: wrong magic number";
    }

    std::unordered_set<std::uint32_t> functions;
    std::vector<std::uint32_t> used; // Functions called or used as entry point.
    std::size_t entryPoints = 0;
    bool isInFunction = false;
    std::uint32_t lastOp = 0;
    std::size_t at = kHeaderWords;
    while (at < words.size())
    {
        const std::size_t count = words[at] >> 16;
        lastOp = words[at] & 0xFFFF;
        if (count == 0 || count > words.size() - at)
        {
            return "it is damaged or truncated: an instruction does not fit";
        }
        if (lastOp == kOpEntryPoint && count >= 4)
        {
            ++entryPoints;
            used.push_back(words[at + 2]);
        }
        else if (lastOp == kOpFunction)
        {
            if (isInFunction || count != 5)
            {
                return "it is damaged: wrong function";
            }
            isInFunction = true;
            functions.insert(words[at + 2]);
        }
        else if (lastOp == kOpFunctionEnd)
        {
            if (!isInFunction)
            {
                return "it is damaged: wrong function";
            }
            isInFunction = false;
        }
        else if (lastOp == kOpFunctionCall && count >= 4)
        {
            used.push_back(words[at + 3]);
        }
        at += count;
    }

    if (entryPoints != 1)
    {
        return "it does not have exactly one entry point";
    }
    if (lastOp != kOpFunctionEnd)
    {
        return "it is truncated: it does not end with a function";
    }
    for (const std::uint32_t function : used)
    {
        if (!functions.contains(function))
        {
            return "it is truncated: a function is missing";
        }
    }
    return {};
}

} // namespace reality::rendercore
