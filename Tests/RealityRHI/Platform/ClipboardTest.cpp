// With the headless platform, whose clipboard is its own: that of the user is not touched.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"

#include <RealityCore/Input/IClipboard.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>

using namespace reality;

TEST_CASE("Clipboard: empty at the start, without logging an error")
{
    const auto system = rhi::WindowSystem::Create(rhi::WindowPlatform::Headless);
    REQUIRE(system);
    const auto log = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scopedLog(log);
    CHECK(system->GetClipboard().GetText().empty());
    CHECK(log->m_entries.empty());
}

TEST_CASE("Clipboard: gives back the last text, in UTF-8 and until its first null character")
{
    const auto system = rhi::WindowSystem::Create(rhi::WindowPlatform::Headless);
    REQUIRE(system);
    core::IClipboard& clipboard = system->GetClipboard();
    CHECK(&clipboard == &system->GetClipboard());

    const std::string text = "r.Tonemap.Mode 1\n\xC3\xB1 \xE2\x82\xAC \xF0\x9F\x8E\xAE";
    clipboard.SetText(text);
    CHECK(clipboard.GetText() == text);
    CHECK(clipboard.GetText() == text);

    // A part of a longer one, without a null character at its end.
    clipboard.SetText(std::string_view(text).substr(0, 9));
    CHECK(clipboard.GetText() == "r.Tonemap");
    clipboard.SetText(std::string_view("one\0two", 7));
    CHECK(clipboard.GetText() == "one");
    clipboard.SetText({});
    CHECK(clipboard.GetText().empty());
}
