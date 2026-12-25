#pragma once

#include <cstdint>

namespace reality::editor
{

// Whether the asset selected in the browser can be given to a field of an asset (AssetPicker::CheckAssign).
enum class AssetAssignment : std::uint8_t
{
    Possible,
    NothingSelected, // Nothing, or a folder.
    WrongType,
    NotCooked,
    AlreadyAssigned
};

} // namespace reality::editor
