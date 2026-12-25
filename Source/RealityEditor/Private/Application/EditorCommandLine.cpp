#include <RealityEditor/Application/EditorCommandLine.h>

#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Application/EditorOptions.h>

#include <array>
#include <charconv>
#include <string_view>
#include <variant>

namespace reality::editor
{
namespace
{

template <typename T>
bool ParseNumber(std::string_view text, T& value)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size();
}

bool ParseCamera(std::string_view text, EditorOptions::CameraPose& pose)
{
    std::array<double, 5> values{};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const std::size_t comma = text.find(',');
        const bool isLast = i + 1 == values.size();
        if (isLast != (comma == std::string_view::npos))
        {
            return false;
        }
        // Not std::from_chars: libc++ has none for floating point. CVarText accepts only finite numbers.
        const auto number = core::CVarText::Parse(core::CVarType::Float, text.substr(0, comma));
        if (!number)
        {
            return false;
        }
        values[i] = std::get<float>(*number);
        text.remove_prefix(isLast ? text.size() : comma + 1);
    }
    pose = {{values[0], values[1], values[2]}, values[3], values[4]};
    return true;
}

bool ParsePath(std::string_view text, std::filesystem::path& path)
{
    const auto parsed = core::Paths::FromUtf8(text);
    if (!parsed || parsed->empty())
    {
        return false;
    }
    path = *parsed;
    return true;
}

} // namespace

std::string EditorCommandLine::Parse(std::span<const std::string> arguments, EditorOptions& options)
{
    EditorOptions result = options;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string_view name = arguments[i];
        if (name == "--gallery")
        {
            result.isGalleryOpen = true;
            continue;
        }
        if (name == "--default-layout")
        {
            result.isDefaultLayout = true;
            continue;
        }
        if (name == "--new-project")
        {
            result.isNewProject = true;
            continue;
        }
        if (name != "--cvar" && name != "--scene" && name != "--project" && name != "--screenshot" && name != "--library"
            && name != "--save-scene"
            && name != "--screenshot-frames" && name != "--splash-screenshot" && name != "--camera" && name != "--panel"
            && name != "--select" && name != "--gizmo" && name != "--gizmo-space"
            && name != "--select-asset" && name != "--asset-layer" && name != "--open-asset"
            && name != "--asset-action"
            && name != "--import" && name != "--add" && name != "--drag" && name != "--drag-at" && name != "--click")
        {
            return "Unknown option: " + arguments[i];
        }
        if (++i == arguments.size())
        {
            return "Missing value of " + std::string(name);
        }
        const std::string_view value = arguments[i];
        bool isValid = true;
        if (name == "--scene")
        {
            isValid = ParsePath(value, result.scene);
        }
        else if (name == "--project")
        {
            isValid = ParsePath(value, result.project);
        }
        else if (name == "--library")
        {
            isValid = ParsePath(value, result.library);
        }
        else if (name == "--save-scene")
        {
            isValid = ParsePath(value, result.saveScene);
        }
        else if (name == "--screenshot")
        {
            isValid = ParsePath(value, result.screenshot);
            result.isDefaultLayout = result.isDefaultLayout || isValid;
        }
        else if (name == "--splash-screenshot")
        {
            isValid = ParsePath(value, result.screenshot);
            result.isDefaultLayout = result.isDefaultLayout || isValid;
            result.isSplashScreenshot = isValid;
            result.screenshotFrames = 5;
        }
        else if (name == "--screenshot-frames")
        {
            isValid = ParseNumber(value, result.screenshotFrames) && result.screenshotFrames > 0;
        }
        else if (name == "--camera")
        {
            EditorOptions::CameraPose pose;
            isValid = ParseCamera(value, pose);
            result.camera = pose;
        }
        else if (name == "--panel")
        {
            result.panel = value;
        }
        else if (name == "--gizmo")
        {
            if (value != "translate" && value != "rotate" && value != "scale")
            {
                return "--gizmo takes translate, rotate or scale";
            }
            result.gizmo = value;
        }
        else if (name == "--gizmo-space")
        {
            if (value != "world" && value != "local")
            {
                return "--gizmo-space takes world or local";
            }
            result.gizmoSpace = value;
        }
        else if (name == "--select")
        {
            result.select = value;
        }
        else if (name == "--select-asset")
        {
            result.selectAsset = value;
        }
        else if (name == "--asset-action")
        {
            result.assetAction = value;
        }
        else if (name == "--open-asset")
        {
            result.openAsset = value;
        }
        else if (name == "--drag")
        {
            result.drag = value;
        }
        else if (name == "--click")
        {
            std::string_view rest = value;
            while (!rest.empty())
            {
                const std::size_t end = rest.find(';');
                std::string_view text = rest.substr(0, end);
                rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
                EditorOptions::Click click;
                if (const std::size_t kind = text.rfind(','); kind != std::string_view::npos)
                {
                    const std::string_view word = text.substr(kind + 1);
                    click.isRight = word == "right";
                    click.isDouble = word == "double";
                    click.isDown = word == "down";
                    click.isUp = word == "up";
                    text = click.isRight || click.isDouble || click.isDown || click.isUp ? text.substr(0, kind) : text;
                }
                const std::size_t comma = text.find(',');
                const auto x = core::CVarText::Parse(core::CVarType::Float, text.substr(0, comma));
                const auto y = comma == std::string_view::npos
                    ? std::nullopt
                    : core::CVarText::Parse(core::CVarType::Float, text.substr(comma + 1));
                if (!x || !y)
                {
                    return "--click needs x,y[,right|double|down|up];...";
                }
                click.position = glm::dvec2(std::get<float>(*x), std::get<float>(*y));
                result.clicks.push_back(click);
            }
        }
        else if (name == "--drag-at")
        {
            const std::string_view text = value;
            const std::size_t comma = text.find(',');
            const auto x = core::CVarText::Parse(core::CVarType::Float, text.substr(0, comma));
            const auto y = comma == std::string_view::npos
                ? std::nullopt
                : core::CVarText::Parse(core::CVarType::Float, text.substr(comma + 1));
            if (!x || !y)
            {
                return "--drag-at needs x,y";
            }
            result.dragAt = glm::dvec2(std::get<float>(*x), std::get<float>(*y));
        }
        else if (name == "--import")
        {
            result.import = value;
        }
        else if (name == "--add")
        {
            result.add = value;
        }
        else if (name == "--asset-layer")
        {
            result.assetLayer = value;
        }
        if (!isValid)
        {
            return "Invalid value of " + std::string(name) + ": " + std::string(value);
        }
    }
    if (!result.library.empty() && result.project.empty())
    {
        return "--library needs --project";
    }
    options = std::move(result);
    return {};
}

} // namespace reality::editor
