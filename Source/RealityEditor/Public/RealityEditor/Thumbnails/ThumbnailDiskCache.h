#pragma once

#include <RealityEditor/Thumbnails/ThumbnailImage.h>
#include <RealityEditor/Thumbnails/ThumbnailKey.h>

#include <filesystem>
#include <memory>
#include <optional>

namespace reality::core
{
class ThreadPool;
}

namespace reality::editor
{

// The thumbnails of a project between two runs of the editor: a .rthumb for each key (ThumbnailFileHeader). All the files are
// read and written in workers.
//
// CVar sys.Editor.Thumbnails.DiskMB: of the whole folder. Defaults to 256; 0: nothing is read nor written. The files that
// have gone longest without being used are removed, once at the start and when writing passes the limit.
//
// Deleting the folder is always safe. A failure is logged once, and the thumbnail is drawn again when it is needed.
//
// Ownership: AssetThumbnails. The ThreadPool must outlive it. Threads: the Game Thread; nothing waits for the disk.
class ThumbnailDiskCache
{
public:
    struct Result
    {
        ThumbnailKey m_key{};
        std::optional<ThumbnailImage> m_image{}; // Empty: it is not there, or is not valid.
    };

    // directory: ProjectLayout::GetEditorCookDirectory() / "Thumbnails", created with the first write. isReadOnly: of a
    // project open as read only, whose folder is not touched.
    ThumbnailDiskCache(std::filesystem::path directory, bool isReadOnly, core::ThreadPool& workers);
    ~ThumbnailDiskCache(); // Waits for the tasks that are running.

    ThumbnailDiskCache(const ThumbnailDiskCache&) = delete;
    ThumbnailDiskCache& operator=(const ThumbnailDiskCache&) = delete;

    void Read(ThumbnailKey key); // Its Result comes exactly once, in this frame or a later one.
    [[nodiscard]] std::optional<Result> TakeResult(); // One of those that have finished, until there are none.

    // To a temporary file that then takes the name, so that a reader never sees half of it.
    void Write(ThumbnailKey key, ThumbnailImage image);

private:
    struct Impl;
    std::shared_ptr<Impl> m_impl; // Shared with the tasks.
};

} // namespace reality::editor
