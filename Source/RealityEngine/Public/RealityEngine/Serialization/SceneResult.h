#pragma once

#include <cstdint>

namespace reality::engine
{

// Outcome of loading or saving a scene or a prefab. See SceneError.
enum class SceneResult : std::uint8_t
{
    Success,

    // Of the file.
    InvalidFile, // Corrupt, of another type, or breaks a rule of SceneData.
    NewerVersion, // It was saved by a newer version of the engine or of the game.

    // Of the content, when it is loaded.
    DuplicateId, // An entity of the World has the same id: the scene is already loaded.
    InvalidTransform, // Not finite, a rotation that is not normalized, a layer out of range or a mobility conflict.
    PrefabNotReady, // PrefabLibrary has not loaded it yet.
    PrefabFailed, // It could not be loaded, or contains itself.

    // When it is saved.
    InvalidPrefabRoot, // Without a transform.
    UnsupportedPrefabChange, // A PrefabMemberComponent has another parent or another order: PrefabLinks::Unpack.
    InvalidValue, // ArchiveSerializer cannot store a component: a text that is not UTF-8.
    // Components of a type that is not registered have different schemas, or a registered type has its name.
    UnknownComponentConflict,
};

} // namespace reality::engine
