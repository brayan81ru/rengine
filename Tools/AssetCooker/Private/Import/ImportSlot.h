#pragma once

#include <Import/ImportSlotKey.h>

#include <string>

namespace reality::cooker
{

// A material slot of an imported model and the material that it has.
struct ImportSlot
{
    ImportSlotKey key{};
    std::string material{}; // Asset path of a .rmat. Empty: the default material of the engine.
};

} // namespace reality::cooker
