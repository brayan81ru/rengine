#pragma once

#include <RealityCore/Assets/AssetInfo.h>
#include <RealityCore/Assets/AssetLoadError.h>
#include <RealityCore/Formats/AssetId.h>

#include <optional>

namespace reality::core
{

class AssetBuffer;

// Where AssetLoader gets the cooked files from. LooseAssetSource reads the output of the cooker. This is also
// the place for packages.
//
// What it has does not change during its life.
//
// Ownership: the application, which passes it to the AssetLoader and keeps it alive as long as it.
// Threads: every function is called from any thread, several at once.
class IAssetSource
{
public:
    virtual ~IAssetSource() = default;

    // Fast: it does not access the disk. Empty if there is no such asset. The result is valid as long as the
    // source.
    virtual std::optional<AssetInfo> Find(AssetId id) const noexcept = 0;

    // Replaces file with the bytes that the cooker wrote, AssetInfo::m_fileSize of them, already uncompressed.
    // It blocks while it reads. AssetLoader calls it inside a task, so an implementation may submit tasks and
    // wait for them.
    //
    // It must detect accidental corruption in the formats that have no hash of their own, which is .dds, but it
    // does not check the content otherwise: the AssetView does.
    //
    // None if it could; otherwise file is not valid.
    [[nodiscard]] virtual AssetLoadError Read(AssetId id, AssetBuffer& file) const noexcept = 0;
};

} // namespace reality::core
