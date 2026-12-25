#include <RealityEditor/Thumbnails/AssetThumbnails.h>

#include "../EditorLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityCore/Log/Log.h>
#include <RealityEditor/Assets/AssetCatalogEntry.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Thumbnails/ThumbnailDiskCache.h>
#include <RealityEditor/Thumbnails/ThumbnailStage.h>
#include <RealityEngine/Application/OffscreenImage.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityEngine/Application/OffscreenViewProxy.h>
#include <RealityEngine/ImGui/ImGuiImages.h>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<bool> CVarEnabled("sys.Editor.Thumbnails.Enabled", true,
                             "Images of the assets in the browser and in the asset fields, instead of the icons.");
core::CVar<std::int32_t> CVarSize("sys.Editor.Thumbnails.Size", 256, "Pixels of the longest side of a thumbnail.",
                                  core::CVarFlags::None,
                                  {.m_min = 64.0, .m_max = ThumbnailImage::kMaxSide, .m_unit = "pixels"});
core::CVar<std::int32_t> CVarIdleFrames("sys.Editor.Thumbnails.IdleFrames", 0,
                                        "Frames without drawing between two thumbnails.", core::CVarFlags::None,
                                        {.m_min = 0.0, .m_unit = "frames"});
core::CVar<std::int32_t> CVarUploads("sys.Editor.Thumbnails.UploadsPerFrame", 8,
                                     "Thumbnails that are given to the GPU in one frame.", core::CVarFlags::None,
                                     {.m_min = 1.0});
core::CVar<std::int32_t> CVarMemoryMB("sys.Editor.Thumbnails.MemoryMB", 64,
                                      "Largest size of the thumbnails in the GPU.", core::CVarFlags::None,
                                      {.m_min = 0.0, .m_unit = "MB"});

enum class State : std::uint8_t
{
    Reading, // From the disk.
    Waiting, // To be drawn.
    Drawing,
    Uploading, // It has its pixels.
    Done,
    Failed, // Until its key changes.
};

struct Thumbnail
{
    core::AssetId asset{};
    core::AssetType type = core::AssetType::Unknown;
    std::string name{}; // For the log.
    ThumbnailKey key{}; // The one wanted.
    ThumbnailKey imageKey{}; // Of the image.
    renderer::ImGuiTextureId image = renderer::ImGuiTextureId::Invalid;
    std::uint64_t bytes = 0; // Of the image.
    std::uint64_t frame = 0; // Of the last Get.
    std::uint64_t order = 0; // Of the last Get, within its frame.
    float aspect = 1.0f;
    State state = State::Reading;
};

struct Upload
{
    ThumbnailKey key{};
    ThumbnailImage image{};
};

} // namespace

struct AssetThumbnails::Impl
{
    explicit Impl(AssetThumbnailsDesc desc)
        : images(desc.images)
        , results(desc.results)
        , disk(std::move(desc.directory), desc.isReadOnly, desc.workers)
    {
    }

    void TakeDisk();
    void TakeDrawn();
    void UploadImages();
    void Evict();
    void Release(Thumbnail& thumbnail);
    Thumbnail* Current();
    Thumbnail* PickNext();
    void Finish(); // The request.
    void Abandon(); // The request, which waits again.

    engine::ImGuiImages& images;
    engine::OffscreenImageExchange& results;
    ThumbnailDiskCache disk;
    ThumbnailStage stage;
    std::unordered_map<std::uint64_t, Thumbnail> thumbnails{}; // By the id of the asset.
    std::deque<Upload> uploads{};
    std::uint64_t frame = 1;
    std::uint64_t order = 0;
    std::uint64_t memory = 0;
    std::uint64_t request = 0; // The last one.
    std::uint64_t current = 0; // Asset being drawn; 0: none.
    ThumbnailKey currentKey{};
    std::int32_t idleLeft = 0;
    std::uint32_t drawnCount = 0;
    std::uint32_t readCount = 0;
    std::uint32_t loggedCount = 0;
    bool canDraw = true; // Of the last Extract.
};

void AssetThumbnails::Impl::TakeDisk()
{
    while (std::optional<ThumbnailDiskCache::Result> result = disk.TakeResult())
    {
        for (auto& [id, thumbnail] : thumbnails)
        {
            if (thumbnail.key == result->m_key && thumbnail.state == State::Reading)
            {
                thumbnail.state = result->m_image ? State::Uploading : State::Waiting;
            }
        }
        if (result->m_image)
        {
            ++readCount;
            uploads.push_back({result->m_key, std::move(*result->m_image)});
        }
    }
}

void AssetThumbnails::Impl::TakeDrawn()
{
    std::optional<engine::OffscreenImage> drawn = results.Take();
    if (!drawn || current == 0 || drawn->m_request != request)
    {
        return; // Of a request that was abandoned.
    }
    Thumbnail* const thumbnail = Current();
    if (thumbnail != nullptr && thumbnail->key == currentKey)
    {
        const std::uint64_t size = std::uint64_t{drawn->m_extent.width} * drawn->m_extent.height * 4;
        if (size == 0 || drawn->m_pixels.size() != size)
        {
            REALITY_LOG(LogEditor, Warning, "Thumbnails: {} cannot be drawn", thumbnail->name);
            thumbnail->state = State::Failed;
        }
        else
        {
            ThumbnailImage image{drawn->m_extent.width, drawn->m_extent.height, std::move(drawn->m_pixels)};
            disk.Write(currentKey, image);
            uploads.push_back({currentKey, std::move(image)});
            thumbnail->state = State::Uploading;
            ++drawnCount;
        }
    }
    Finish();
}

void AssetThumbnails::Impl::UploadImages()
{
    for (std::int32_t left = std::max(CVarUploads.Get(), 1); left > 0 && !uploads.empty(); --left)
    {
        const Upload upload = std::move(uploads.front());
        uploads.pop_front();
        for (auto& [id, thumbnail] : thumbnails)
        {
            if (thumbnail.key != upload.key || thumbnail.state != State::Uploading)
            {
                continue;
            }
            Release(thumbnail);
            thumbnail.image = images.Create(upload.image.m_width, upload.image.m_height, upload.image.m_pixels);
            thumbnail.imageKey = upload.key;
            thumbnail.bytes = upload.image.m_pixels.size();
            thumbnail.aspect = static_cast<float>(upload.image.m_width) / static_cast<float>(upload.image.m_height);
            thumbnail.state = State::Done;
            memory += thumbnail.bytes;
        }
    }
}

void AssetThumbnails::Impl::Release(Thumbnail& thumbnail)
{
    images.Release(thumbnail.image);
    memory -= thumbnail.bytes;
    thumbnail.image = renderer::ImGuiTextureId::Invalid;
    thumbnail.imageKey = {};
    thumbnail.bytes = 0;
}

void AssetThumbnails::Impl::Evict()
{
    const std::uint64_t limit = static_cast<std::uint64_t>(std::max(CVarMemoryMB.Get(), 0)) * 1024u * 1024u;
    while (memory > limit)
    {
        auto oldest = thumbnails.end();
        for (auto it = thumbnails.begin(); it != thumbnails.end(); ++it)
        {
            const Thumbnail& thumbnail = it->second;
            // Never those that were drawn in the last frame.
            if (thumbnail.image != renderer::ImGuiTextureId::Invalid && thumbnail.frame + 1 < frame
                && (oldest == thumbnails.end() || thumbnail.frame < oldest->second.frame))
            {
                oldest = it;
            }
        }
        if (oldest == thumbnails.end())
        {
            return;
        }
        Release(oldest->second);
        thumbnails.erase(oldest);
    }
}

Thumbnail* AssetThumbnails::Impl::Current()
{
    const auto found = thumbnails.find(current);
    return found == thumbnails.end() ? nullptr : &found->second;
}

// Only what is still asked for: the last frame first, and in the order of the screen within it.
Thumbnail* AssetThumbnails::Impl::PickNext()
{
    Thumbnail* next = nullptr;
    for (auto& [id, thumbnail] : thumbnails)
    {
        if (thumbnail.state == State::Waiting && thumbnail.frame + 1 >= frame
            && (next == nullptr || thumbnail.frame > next->frame
                || (thumbnail.frame == next->frame && thumbnail.order < next->order)))
        {
            next = &thumbnail;
        }
    }
    return next;
}

void AssetThumbnails::Impl::Finish()
{
    current = 0;
    currentKey = {};
    idleLeft = std::max(CVarIdleFrames.Get(), 0);
    stage.Clear();
}

void AssetThumbnails::Impl::Abandon()
{
    if (Thumbnail* const thumbnail = current == 0 ? nullptr : Current();
        thumbnail != nullptr && thumbnail->state == State::Drawing)
    {
        thumbnail->state = State::Waiting;
    }
    current = 0;
    currentKey = {};
    stage.Clear();
}

AssetThumbnails::AssetThumbnails(AssetThumbnailsDesc desc)
    : m_impl(std::make_unique<Impl>(std::move(desc)))
{
}

AssetThumbnails::~AssetThumbnails()
{
    for (auto& [id, thumbnail] : m_impl->thumbnails)
    {
        m_impl->Release(thumbnail);
    }
}

void AssetThumbnails::Update()
{
    Impl& impl = *m_impl;
    ++impl.frame;
    impl.order = 0;
    impl.TakeDisk();
    impl.TakeDrawn();
    impl.UploadImages();
    impl.Evict();
    const std::uint32_t count = impl.drawnCount + impl.readCount;
    if (count != impl.loggedCount && !IsBusy())
    {
        impl.loggedCount = count;
        REALITY_LOG(LogEditor, Info, "Thumbnails: {} drawn and {} from the disk", impl.drawnCount, impl.readCount);
    }
}

ThumbnailView AssetThumbnails::Get(const AssetCatalogEntry& entry)
{
    if (!CVarEnabled.Get() || !ThumbnailStage::CanShow(entry.m_type))
    {
        return {};
    }
    Impl& impl = *m_impl;
    const ThumbnailKey key = ThumbnailKey::Make(entry);
    auto found = impl.thumbnails.find(entry.m_id.m_value);
    if (key.m_value == 0)
    {
        if (found == impl.thumbnails.end())
        {
            return {};
        }
        return {found->second.image, found->second.aspect, true};
    }
    if (found == impl.thumbnails.end())
    {
        found = impl.thumbnails
                    .emplace(entry.m_id.m_value,
                             Thumbnail{.asset = entry.m_id, .type = entry.m_type, .name = entry.m_path})
                    .first;
    }
    Thumbnail& thumbnail = found->second;
    thumbnail.frame = impl.frame;
    thumbnail.order = ++impl.order;
    if (thumbnail.key != key)
    {
        thumbnail.key = key;
        thumbnail.type = entry.m_type;
        if (thumbnail.imageKey == key)
        {
            thumbnail.state = State::Done;
        }
        else
        {
            thumbnail.state = State::Reading;
            impl.disk.Read(key);
        }
    }
    return {thumbnail.image, thumbnail.aspect,
            thumbnail.image != renderer::ImGuiTextureId::Invalid && thumbnail.imageKey != key};
}

void AssetThumbnails::Extract(SceneSession& session, bool canDraw, engine::OffscreenViewProxy& view)
{
    Impl& impl = *m_impl;
    view.Clear();
    impl.canDraw = canDraw && CVarEnabled.Get();
    if (!impl.canDraw)
    {
        impl.Abandon();
        return;
    }
    if (impl.current != 0)
    {
        const Thumbnail* const thumbnail = impl.Current();
        if (thumbnail == nullptr || thumbnail->key != impl.currentKey || thumbnail->state != State::Drawing)
        {
            impl.Abandon();
        }
    }
    if (impl.current == 0)
    {
        if (impl.idleLeft > 0)
        {
            --impl.idleLeft;
            return;
        }
        Thumbnail* const next = impl.PickNext();
        if (next == nullptr)
        {
            return;
        }
        next->state = State::Drawing;
        impl.current = next->asset.m_value;
        impl.currentKey = next->key;
        ++impl.request;
        impl.stage.Show(next->asset, next->type);
    }
    const auto size = static_cast<std::uint32_t>(
        std::clamp<std::int32_t>(CVarSize.Get(), 64, static_cast<std::int32_t>(ThumbnailImage::kMaxSide)));
    if (impl.stage.Extract(session, size, view) == ThumbnailStageStatus::Failed)
    {
        Thumbnail* const thumbnail = impl.Current();
        REALITY_LOG(LogEditor, Warning, "Thumbnails: {} cannot be drawn", thumbnail->name);
        thumbnail->state = State::Failed;
        impl.Finish();
        view.Clear();
        return;
    }
    view.m_request = impl.request;
}

bool AssetThumbnails::IsBusy() const noexcept
{
    const Impl& impl = *m_impl;
    if (!CVarEnabled.Get())
    {
        return false;
    }
    if (!impl.uploads.empty() || impl.current != 0)
    {
        return true;
    }
    return std::ranges::any_of(impl.thumbnails, [&impl](const auto& pair) {
        const Thumbnail& thumbnail = pair.second;
        return thumbnail.state == State::Reading
            || (impl.canDraw && thumbnail.state == State::Waiting && thumbnail.frame + 1 >= impl.frame);
    });
}

} // namespace reality::editor
