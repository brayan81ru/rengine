#include <RealityEditor/Thumbnails/ThumbnailDiskCache.h>

#include "../EditorLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Thumbnails/ThumbnailFileHeader.h>

#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

core::CVar<std::int32_t> CVarDiskMB("sys.Editor.Thumbnails.DiskMB", 256,
                                    "Largest size of the folder of thumbnails of a project. 0: nothing is kept there.",
                                    core::CVarFlags::None, {.m_min = 0.0, .m_unit = "MB"});

constexpr std::uint64_t kMaxPixelSize =
    std::uint64_t{ThumbnailImage::kMaxSide} * ThumbnailImage::kMaxSide * 4;

std::uint64_t DiskLimit() noexcept
{
    return static_cast<std::uint64_t>(std::max(CVarDiskMB.Get(), 0)) * 1024u * 1024u;
}

std::optional<ThumbnailImage> Load(const fs::path& file, std::uint64_t key)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    if (error || size < sizeof(ThumbnailFileHeader) || size > sizeof(ThumbnailFileHeader) + kMaxPixelSize)
    {
        return std::nullopt;
    }
    const auto bytes = core::FileSystem::ReadBinary(file);
    if (!bytes || bytes->size() != size)
    {
        return std::nullopt;
    }
    ThumbnailFileHeader header;
    std::memcpy(&header, bytes->data(), sizeof(header));
    const std::uint64_t pixels = std::uint64_t{header.m_width} * header.m_height * 4;
    if (header.m_magic != ThumbnailFileHeader::kMagic || header.m_formatVersion != ThumbnailFileHeader::kFormatVersion
        || header.m_headerSize != sizeof(header) || header.m_key != key || header.m_pixelOffset != sizeof(header)
        || header.m_width == 0 || header.m_width > ThumbnailImage::kMaxSide || header.m_height == 0
        || header.m_height > ThumbnailImage::kMaxSide || header.m_pixelSize != pixels
        || header.m_fileSize != size || size != sizeof(header) + pixels)
    {
        return std::nullopt;
    }
    ThumbnailImage image{.m_width = header.m_width, .m_height = header.m_height};
    image.m_pixels.assign(bytes->begin() + sizeof(header), bytes->end());
    if (core::Fnv1a64::Hash(std::span<const std::byte>(image.m_pixels)) != header.m_pixelHash)
    {
        return std::nullopt;
    }
    return image;
}

} // namespace

struct ThumbnailDiskCache::Impl
{
    fs::path FileOf(std::uint64_t key) const
    {
        char name[32];
        std::snprintf(name, sizeof(name), "%016" PRIx64 ".rthumb", key);
        return directory / name;
    }

    void Report(const char* what)
    {
        if (!hasFailed.exchange(true))
        {
            REALITY_LOG(LogEditor, Warning, "Thumbnails: {}; they are drawn again when needed", what);
        }
    }

    // Under disk. Measures the folder and, over the limit, removes what has gone longest without being used.
    void Trim(std::uint64_t limit)
    {
        struct File
        {
            fs::file_time_type time{};
            std::uint64_t size = 0;
            fs::path path{};
        };
        std::vector<File> files;
        std::uint64_t total = 0;
        std::error_code error;
        for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
        {
            const fs::path& path = it->path();
            std::error_code missing;
            if (path.extension() == ".tmp") // Of a run that ended while writing.
            {
                fs::remove(path, missing);
                continue;
            }
            if (path.extension() != ".rthumb")
            {
                continue;
            }
            File file{it->last_write_time(missing), it->file_size(missing), path};
            if (!missing)
            {
                total += file.size;
                files.push_back(std::move(file));
            }
        }
        if (total > limit)
        {
            std::ranges::sort(files, {}, &File::time);
            // Some room, so that not every write has to trim.
            const std::uint64_t target = limit - limit / 10;
            for (const File& file : files)
            {
                if (total <= target)
                {
                    break;
                }
                std::error_code missing;
                if (fs::remove(file.path, missing))
                {
                    total -= file.size;
                }
            }
        }
        size = total;
    }

    fs::path directory;
    bool isReadOnly = false;
    core::ThreadPool* workers = nullptr;
    std::mutex results;
    std::deque<Result> finished; // Under results.
    std::mutex disk; // Writes and trims, one at a time.
    std::uint64_t size = 0; // Of the folder. Under disk.
    std::atomic<bool> hasFailed = false;
    std::vector<core::TaskHandle> tasks; // Game Thread only.

    void Run(std::function<void()> function)
    {
        std::erase_if(tasks, [this](core::TaskHandle task) { return workers->IsComplete(task); });
        tasks.push_back(workers->Submit(std::move(function), core::TaskPriority::Background));
    }
};

ThumbnailDiskCache::ThumbnailDiskCache(std::filesystem::path directory, bool isReadOnly, core::ThreadPool& workers)
    : m_impl(std::make_shared<Impl>())
{
    m_impl->directory = std::move(directory);
    m_impl->isReadOnly = isReadOnly;
    m_impl->workers = &workers;
    if (const std::uint64_t limit = DiskLimit(); !isReadOnly && limit != 0)
    {
        m_impl->Run([impl = m_impl, limit] {
            const std::lock_guard lock(impl->disk);
            impl->Trim(limit);
        });
    }
}

ThumbnailDiskCache::~ThumbnailDiskCache()
{
    for (const core::TaskHandle task : m_impl->tasks)
    {
        m_impl->workers->Wait(task);
    }
}

void ThumbnailDiskCache::Read(ThumbnailKey key)
{
    if (DiskLimit() == 0)
    {
        const std::lock_guard lock(m_impl->results);
        m_impl->finished.push_back({.m_key = key});
        return;
    }
    m_impl->Run([impl = m_impl, key] {
        Result result{.m_key = key};
        const fs::path file = impl->FileOf(key.m_value);
        result.m_image = Load(file, key.m_value);
        if (result.m_image && !impl->isReadOnly)
        {
            std::error_code ignored;
            fs::last_write_time(file, fs::file_time_type::clock::now(), ignored); // Used.
        }
        const std::lock_guard lock(impl->results);
        impl->finished.push_back(std::move(result));
    });
}

std::optional<ThumbnailDiskCache::Result> ThumbnailDiskCache::TakeResult()
{
    const std::lock_guard lock(m_impl->results);
    if (m_impl->finished.empty())
    {
        return std::nullopt;
    }
    std::optional<Result> result(std::move(m_impl->finished.front()));
    m_impl->finished.pop_front();
    return result;
}

void ThumbnailDiskCache::Write(ThumbnailKey key, ThumbnailImage image)
{
    const std::uint64_t limit = DiskLimit();
    if (m_impl->isReadOnly || limit == 0)
    {
        return;
    }
    m_impl->Run([impl = m_impl, key, limit, image = std::move(image)] {
        ThumbnailFileHeader header;
        header.m_key = key.m_value;
        header.m_width = image.m_width;
        header.m_height = image.m_height;
        header.m_pixelSize = image.m_pixels.size();
        header.m_fileSize = sizeof(header) + image.m_pixels.size();
        header.m_pixelHash = core::Fnv1a64::Hash(std::span<const std::byte>(image.m_pixels));
        std::vector<std::byte> bytes(sizeof(header));
        std::memcpy(bytes.data(), &header, sizeof(header));
        bytes.insert(bytes.end(), image.m_pixels.begin(), image.m_pixels.end());

        const std::lock_guard lock(impl->disk);
        const fs::path file = impl->FileOf(key.m_value);
        fs::path temporary = file;
        temporary += ".tmp";
        std::error_code error;
        fs::create_directories(impl->directory, error);
        if (!core::FileSystem::WriteBinary(temporary, bytes))
        {
            impl->Report("the folder of the cache cannot be written");
            return;
        }
        fs::rename(temporary, file, error);
        if (error)
        {
            fs::remove(temporary, error);
            impl->Report("a file of the cache cannot be replaced");
            return;
        }
        impl->size += bytes.size();
        if (impl->size > limit)
        {
            impl->Trim(limit);
        }
    });
}

} // namespace reality::editor
