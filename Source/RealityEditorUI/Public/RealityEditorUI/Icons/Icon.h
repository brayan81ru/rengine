#pragma once

#include <cstdint>

namespace reality::editorui
{

// What an icon means, not what it looks like: several share the same drawing. To add one, write it here and give it its
// glyph in IconCodepoint.h. Never saved to a file, so the order is free.
enum class Icon : std::uint8_t
{
    None = 0,
    Search,
    ChevronDown,
    ChevronRight,
    Check,
    Close,
    Plus,
    Trash,
    Duplicate,
    Save,
    Refresh,
    Play,
    Pause,
    Stop,
    Move,
    Rotate,
    Scale,
    Local,
    World,
    Grid,
    List,
    Settings,
    Sliders,
    Package,
    Warning,
    Error,
    Info,
    Success,
    Camera,
    Light,
    Cube,
    Sphere,
    Capsule,
    Terminal,
    Hierarchy,
    Inspector,
    Project,
    Console,
    Eye,
    Magnet,
    Layers,
    Code,
    Clock,
    Link,
    Folder,
    File,
    Scene,
    Material,
    Texture,
    Mesh,
    Script,
    Audio,
    Prefab,
    Environment,
    Select,
    Pivot,
    Focus,
    Reset,
    ArrowLeft,
    Count,
};

} // namespace reality::editorui
