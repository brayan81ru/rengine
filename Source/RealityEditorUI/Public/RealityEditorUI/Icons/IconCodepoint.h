#pragma once

#include <RealityEditorUI/Icons/Icon.h>

namespace reality::editorui
{

// The glyph of each icon in Phosphor.ttf (Phosphor Icons, regular weight, MIT). 0 for None and Count. An icon without a
// case here is a compiler warning, and a test checks that the font has all of them.
constexpr char32_t GetIconCodepoint(Icon icon) noexcept
{
    switch (icon)
    {
    case Icon::None: return 0;
    case Icon::Search: return 0xE30C; // magnifying-glass
    case Icon::ChevronDown: return 0xE136; // caret-down
    case Icon::ChevronRight: return 0xE13A; // caret-right
    case Icon::Check: return 0xE182; // check
    case Icon::Close: return 0xE4F6; // x
    case Icon::Plus: return 0xE3D4; // plus
    case Icon::Trash: return 0xE4A6; // trash
    case Icon::Duplicate: return 0xE1CA; // copy
    case Icon::Save: return 0xE248; // floppy-disk
    case Icon::Refresh: return 0xE094; // arrows-clockwise
    case Icon::Play: return 0xE3D0; // play
    case Icon::Pause: return 0xE39E; // pause
    case Icon::Stop: return 0xE46C; // stop
    case Icon::Move: return 0xE0A4; // arrows-out-cardinal
    case Icon::Rotate: return 0xE036; // arrow-clockwise
    case Icon::Scale: return 0xE1D0; // corners-out
    case Icon::Local: return 0xE1DA; // cube
    case Icon::World: return 0xE288; // globe
    case Icon::Grid: return 0xE296; // grid-four
    case Icon::List: return 0xE2F0; // list
    case Icon::Settings: return 0xE272; // gear-six
    case Icon::Sliders: return 0xE432; // sliders
    case Icon::Package: return 0xE390; // package
    case Icon::Warning: return 0xE4E0; // warning
    case Icon::Error: return 0xE4F8; // x-circle
    case Icon::Info: return 0xE2CE; // info
    case Icon::Success: return 0xE184; // check-circle
    case Icon::Camera: return 0xE4DA; // video-camera
    case Icon::Light: return 0xE2DC; // lightbulb
    case Icon::Cube: return 0xE1DA; // cube
    case Icon::Sphere: return 0xEE66; // sphere
    case Icon::Capsule: return 0xE700; // pill
    case Icon::Terminal: return 0xEAE8; // terminal-window
    case Icon::Hierarchy: return 0xE67C; // tree-structure
    case Icon::Inspector: return 0xE432; // sliders
    case Icon::Project: return 0xE260; // folders
    case Icon::Console: return 0xEAE8; // terminal-window
    case Icon::Eye: return 0xE220; // eye
    case Icon::Magnet: return 0xE680; // magnet
    case Icon::Layers: return 0xE466; // stack
    case Icon::Code: return 0xE1BC; // code
    case Icon::Clock: return 0xE19A; // clock
    case Icon::Link: return 0xE2E2; // link
    case Icon::Folder: return 0xE24A; // folder
    case Icon::File: return 0xE230; // file
    case Icon::Scene: return 0xE32E; // monitor
    case Icon::Material: return 0xE6C8; // palette
    case Icon::Texture: return 0xE2CA; // image
    case Icon::Mesh: return 0xE1DA; // cube
    case Icon::Script: return 0xE1BC; // code
    case Icon::Audio: return 0xE340; // music-notes
    case Icon::Prefab: return 0xE390; // package
    case Icon::Environment: return 0xE288; // globe
    case Icon::Select: return 0xE1DC; // cursor
    case Icon::Pivot: return 0xE1D6; // crosshair
    case Icon::Focus: return 0xE1D4; // crop
    case Icon::Reset: return 0xE1A0; // clock-counter-clockwise
    case Icon::ArrowLeft: return 0xE058; // arrow-left
    case Icon::Count: break;
    }
    return 0;
}

} // namespace reality::editorui
