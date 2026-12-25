#pragma once

#include <RealityEngine/Transform/Tag.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reality::engine
{

// The names of the tags, because Tag only has their hash. Only for tools: the game neither needs nor has it.
//
// Ownership: the application, which passes it by reference to whoever shows tags.
// Threads: one thread; const functions are safe from any while nobody writes.
class TagNames
{
public:
    // The tag of that name, known from now on. name: not empty (asserted). Two names with the same hash are an error that
    // is logged: the first one stays.
    Tag Add(std::string_view name);

    // Empty if it is not known. Valid while the object lives.
    std::string_view Find(Tag tag) const noexcept;

    // The name, or the hash as "0x0123456789ABCDEF".
    std::string GetText(Tag tag) const;

    // Sorted by name.
    std::vector<std::string_view> GetAll() const;

    // One name per line, in UTF-8 and sorted. Read adds to those that there are; blank lines are ignored.
    std::string Write() const;
    void Read(std::string_view text);

private:
    std::map<Tag, std::string> m_names; // Its elements do not move.
};

} // namespace reality::engine
