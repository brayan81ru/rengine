#include <RealityEditor/Import/ImportPlanner.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

constexpr std::array<std::string_view, 12> kExtensions{".glb", ".obj", ".png", ".jpg", ".jpeg", ".tga",
                                                       ".tif", ".tiff", ".hdr", ".exr", ".ttf", ".otf"};

std::string Lower(std::string text)
{
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string Utf8(const fs::path& path)
{
    std::string text = core::Paths::ToUtf8(path).value_or("?");
    std::ranges::replace(text, '\\', '/');
    return text;
}

bool IsSupported(const fs::path& file)
{
    return std::ranges::find(kExtensions, Lower(Utf8(file.extension()))) != kExtensions.end();
}

// The names of assets are printable ASCII: anything else becomes '_'.
std::string Sanitize(std::string_view name)
{
    std::string result(name);
    for (char& c : result)
    {
        if (c < 32 || c > 126 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos)
        {
            c = '_';
        }
    }
    return result;
}

std::string Join(std::string_view folder, std::string_view name)
{
    return folder.empty() ? std::string(name) : std::string(folder) + "/" + std::string(name);
}

struct Planner
{
    const fs::path& sources;
    std::uintmax_t maxFileBytes = 0;
    ImportPlan plan{};

    bool IsReadable(const fs::path& file)
    {
        std::error_code error;
        const std::uintmax_t size = fs::file_size(file, error);
        if (error || size > maxFileBytes)
        {
            plan.m_errors.push_back(Utf8(file) + (error ? ": cannot be read" : ": is larger than the limit of an import"));
            return false;
        }
        return true;
    }

    bool HasSameContent(const fs::path& a, const fs::path& b) const
    {
        std::error_code error;
        if (fs::file_size(a, error) != fs::file_size(b, error) || error)
        {
            return false;
        }
        const auto first = core::FileSystem::ReadText(a);
        return first && first == core::FileSystem::ReadText(b);
    }

    fs::path InSources(const std::string& target) const
    {
        return sources / core::Paths::FromUtf8(target).value_or(fs::path());
    }

    const ImportFileCopy* FindCopy(const std::string& target) const
    {
        const auto found = std::ranges::find_if(
            plan.m_copies, [&](const ImportFileCopy& copy) { return Lower(copy.m_target) == Lower(target); });
        return found == plan.m_copies.end() ? nullptr : &*found;
    }

    // Whether an asset of the same type already has that name, whatever its extension: both would be cooked as one.
    bool IsTaken(const std::string& target) const
    {
        const auto kind = assetmeta::AssetImporterKinds::FromSourcePath(target);
        const std::string stem = Lower(target.substr(0, target.rfind('.')));
        const auto clashes = [&](const std::string& other) {
            return Lower(other.substr(0, other.rfind('.'))) == stem
                && assetmeta::AssetImporterKinds::FromSourcePath(other) == kind;
        };
        if (std::ranges::any_of(plan.m_copies, [&](const ImportFileCopy& copy) { return clashes(copy.m_target); }))
        {
            return true;
        }
        std::error_code error;
        for (const fs::directory_entry& entry : fs::directory_iterator(InSources(target).parent_path(), error))
        {
            const std::size_t slash = target.rfind('/');
            const std::string folder = slash == std::string::npos ? std::string() : target.substr(0, slash);
            if (clashes(Join(folder, Utf8(entry.path().filename()))))
            {
                return true;
            }
        }
        return false;
    }

    // A file that another one names: it keeps its name, so a different one that is already there is an error.
    void AddCompanion(const fs::path& file, const std::string& target)
    {
        std::error_code error;
        if (!core::AssetPath::IsValid(target))
        {
            plan.m_errors.push_back(Utf8(file) + ": this name cannot be used in the project; rename it");
            return;
        }
        if (const ImportFileCopy* const planned = FindCopy(target))
        {
            if (!HasSameContent(planned->m_source, file))
            {
                plan.m_errors.push_back(target + ": two different files would have this name");
            }
            return;
        }
        if (fs::exists(InSources(target), error))
        {
            if (!HasSameContent(InSources(target), file))
            {
                plan.m_errors.push_back(target + " already exists with another content");
            }
            return;
        }
        plan.m_copies.push_back({file, target});
    }

    // The file that a line of a .obj or a .mtl names, only inside the folder of the file that names it.
    std::optional<fs::path> Named(const fs::path& directory, std::string_view name)
    {
        const auto relative = core::Paths::FromUtf8(name);
        std::error_code error;
        if (!relative || relative->empty() || relative->has_root_path()
            || std::ranges::find(*relative, fs::path("..")) != relative->end()
            || !fs::is_regular_file(directory / *relative, error))
        {
            return std::nullopt;
        }
        return relative->lexically_normal();
    }

    // Follows the lines "keyword ... file" of file, which is in directory, to the folder of targets.
    void AddNamed(const fs::path& file, const std::string& folder, bool isObj)
    {
        if (!IsReadable(file))
        {
            return;
        }
        const std::string text = core::FileSystem::ReadText(file).value_or(std::string());
        std::string_view rest = text;
        while (!rest.empty())
        {
            const std::size_t end = rest.find('\n');
            std::string_view line = rest.substr(0, end);
            rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            {
                line.remove_suffix(1);
            }
            line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
            const std::size_t space = line.find_first_of(" \t");
            if (space == std::string_view::npos)
            {
                continue;
            }
            const std::string keyword = Lower(std::string(line.substr(0, space)));
            const bool isNaming = isObj ? keyword == "mtllib"
                                        : keyword.starts_with("map_") || keyword == "bump" || keyword == "disp"
                                              || keyword == "norm";
            if (!isNaming)
            {
                continue;
            }
            std::string_view name = line.substr(line.find_first_not_of(" \t", space));
            auto found = Named(file.parent_path(), name);
            if (!found) // After its options.
            {
                found = Named(file.parent_path(), name.substr(name.find_last_of(" \t") + 1));
            }
            if (!found)
            {
                continue; // The cooker says what is missing.
            }
            const fs::path named = file.parent_path() / *found;
            if (!IsReadable(named))
            {
                continue;
            }
            const std::string target = Join(folder, Utf8(*found));
            AddCompanion(named, target);
            if (isObj)
            {
                const std::size_t slash = target.rfind('/');
                AddNamed(named, slash == std::string::npos ? std::string() : target.substr(0, slash), false);
            }
        }
    }

    void AddFile(const fs::path& file, const std::string& folder)
    {
        const std::string extension = Lower(Utf8(file.extension()));
        if (!IsSupported(file))
        {
            plan.m_errors.push_back(Utf8(file.filename())
                                    + (extension == ".gltf" ? ": glTF with separate files is not supported; export it as .glb"
                                                            : ": this type of file cannot be imported"));
            return;
        }
        if (!IsReadable(file))
        {
            return;
        }
        const std::string stem = Sanitize(Utf8(file.stem()));
        std::string target = Join(folder, stem + extension);
        std::error_code error;
        for (int number = 1; IsTaken(target); ++number)
        {
            if (fs::exists(InSources(target), error) && HasSameContent(InSources(target), file))
            {
                plan.m_assets.push_back(target); // Already imported: only shown.
                return;
            }
            target = Join(folder, stem + "_" + std::to_string(number) + extension);
        }
        if (!core::AssetPath::IsValid(target))
        {
            plan.m_errors.push_back(Utf8(file.filename()) + ": this name cannot be used in the project");
            return;
        }
        plan.m_copies.push_back({file, target});
        plan.m_assets.push_back(target);
        if (extension == ".glb" || extension == ".obj")
        {
            plan.m_models.push_back(target);
        }
        if (extension == ".obj")
        {
            AddNamed(file, folder, true);
        }
    }
};

} // namespace

const char* ImportPlanner::GetPatterns() noexcept
{
    return "*.glb;*.obj;*.png;*.jpg;*.jpeg;*.tga;*.tif;*.tiff;*.hdr;*.exr;*.ttf;*.otf";
}

ImportPlan ImportPlanner::Plan(std::span<const fs::path> selected, std::string_view folder,
                               const fs::path& sourceDirectory, std::uintmax_t maxFileBytes)
{
    Planner planner{sourceDirectory, maxFileBytes, {}};
    for (const fs::path& chosen : selected)
    {
        std::error_code error;
        if (!fs::is_directory(chosen, error))
        {
            planner.AddFile(chosen, std::string(folder));
            continue;
        }
        const fs::path directory = chosen.has_filename() ? chosen : chosen.parent_path();
        std::vector<fs::path> files;
        for (fs::recursive_directory_iterator it(directory, fs::directory_options::skip_permission_denied, error), end;
             !error && it != end; it.increment(error))
        {
            if (it->is_regular_file(error) && IsSupported(it->path()))
            {
                files.push_back(it->path());
            }
        }
        std::ranges::sort(files);
        // Models first, so that their textures keep their names.
        std::ranges::stable_partition(files, [](const fs::path& file) { return Lower(Utf8(file.extension())) == ".obj"; });
        for (const fs::path& file : files)
        {
            const std::string relative = Utf8(file.lexically_relative(directory).parent_path());
            const std::string target = Join(Join(folder, Sanitize(Utf8(directory.filename()))), relative);
            const std::string parent = relative.empty() ? target.substr(0, target.size() - 1) : target;
            // A texture that a model has already brought is not imported twice.
            const std::string name = Join(parent, Utf8(file.filename()));
            if (planner.FindCopy(name) == nullptr)
            {
                planner.AddFile(file, parent);
            }
            else
            {
                planner.plan.m_assets.push_back(name);
            }
        }
    }
    if (planner.plan.m_copies.empty() && planner.plan.m_assets.empty() && planner.plan.m_errors.empty())
    {
        planner.plan.m_errors.emplace_back("There is nothing to import");
    }
    return std::move(planner.plan);
}

} // namespace reality::editor
