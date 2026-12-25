#pragma once

#include <RealityCore/CVar/CVarLayer.h>
#include <RealityCore/Config/ConfigLoadResult.h>

#include <filesystem>

namespace reality::core
{

class CVarRegistry;

// Moves one CVar layer between the registry and the [CVars] section of an .ini file.
// The caller chooses paths and layers: Project from ProjectSettings/Engine.ini, User from its data folder.
//
// Files larger than 1 MiB are refused as Unreadable.
//
// Stateless. Blocking file access: call it from the Game Thread at startup and shutdown, or from a
// background task. Concurrent calls must not use the same file.
class CVarIniFile
{
public:
    // Replaces the layer with the contents of the file. Leaves it untouched unless Loaded.
    static ConfigLoadResult Load(const std::filesystem::path& path, CVarLayer layer, CVarRegistry& registry);

    // Writes the values of the layer to the [CVars] section and preserves the rest of an existing
    // file. An entry absent from the layer is removed only if Load would have applied it to a
    // registered CVar: those of unregistered CVars, malformed names, invalid values and layers
    // forbidden by the flags are kept byte for byte.
    // Creates the parent directory. The file is replaced atomically: a crash leaves the old or the
    // new contents. Returns false, without touching it, if an existing file cannot be read or the
    // result would exceed the size limit. Values that are already written in an equivalent way, such
    // as "1" for "true", are kept as they are.
    [[nodiscard]] static bool Save(const std::filesystem::path& path, CVarLayer layer, const CVarRegistry& registry);
};

} // namespace reality::core
