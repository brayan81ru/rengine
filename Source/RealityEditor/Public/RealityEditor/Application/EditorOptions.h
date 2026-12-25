#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reality::editor
{

// What the command line asks for in one run. What the user configures is a CVar, which also has its option: --cvar.
struct EditorOptions
{
    struct CameraPose
    {
        glm::dvec3 position{0.0};
        double yaw = 0.0; // Degrees, see EditorCamera.
        double pitch = 0.0;
    };

    std::filesystem::path scene{}; // --scene <file.rscene>. Empty: DefaultScene.
    // --project <folder or Project.rproject>. Empty: the Project Hub.
    std::filesystem::path project{};
    std::filesystem::path library{}; // --library <folder>. Empty: Library/ in the project.
    bool isNewProject = false; // --new-project: the Hub starts in the form of a new project.
    // --save-scene <file.rscene>: saves the scene once it is open, such as to make a template.
    std::filesystem::path saveScene{};

    // --screenshot <file.png>: saves the window and quits. The exit code says whether it could.
    std::filesystem::path screenshot{};
    // --screenshot-frames <n>: drawn since the scene is ready, so that its assets have time to load. At least 1.
    std::uint32_t screenshotFrames = 60;
    // --splash-screenshot <file.png>: as --screenshot, of the loading splash, which stays until it is saved.
    bool isSplashScreenshot = false;

    std::optional<CameraPose> camera{}; // --camera x,y,z,yaw,pitch
    std::string panel{}; // --panel <id>: brings it to the front.
    bool isGalleryOpen = false; // --gallery
    // --select <name,name>: selects the first entity of each name once the scene is open, the last one active.
    std::string select{};
    // --gizmo <translate|rotate|scale>: the tool at the start. Empty: none.
    std::string gizmo{};
    // --gizmo-space <world|local>: the axes of the gizmo at the start. Empty: world.
    std::string gizmoSpace{};
    // --select-asset <path,path>: selects them in the content browser, so that the inspector shows their settings.
    std::string selectAsset{};
    // --open-asset <path,path>: opens their documents, the last one active.
    std::string openAsset{};
    // --asset-action <menu|rename|delete|users>: what the content browser does with the selection of --select-asset.
    std::string assetAction{};
    // --asset-layer <Cook|Platform/macos|Profile/Demo>: the tab of the cooking settings. Empty: the first one.
    std::string assetLayer{};
    // --import <file,file>: imports them into the root of the project once the sources have been read.
    std::string import{};
    // --add <asset path>: adds that mesh to the scene once it is cooked, as the browser does.
    std::string add{};
    // --drag <asset path> --drag-at <x,y>: as if that asset were dragged from the browser over that point of the window,
    // to see the feedback in a screenshot.
    std::string drag{};
    std::optional<glm::dvec2> dragAt{};
    struct Click
    {
        glm::dvec2 position{0.0};
        bool isRight = false;
        bool isDouble = false;
        bool isDown = false; // Presses and keeps the button, to drag: the next "up" releases it.
        bool isUp = false; // Moves there with the button held, and releases it.
    };
    // --click <x,y[,right|double|down|up];...>: clicks the window in that order, to see in a screenshot what they open.
    std::vector<Click> clicks{};
    bool isDefaultLayout = false; // --default-layout: neither reads nor writes the one of the user. Implied by --screenshot.
};

} // namespace reality::editor
