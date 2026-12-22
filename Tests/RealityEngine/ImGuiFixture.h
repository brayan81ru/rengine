#pragma once

#include <RealityCore/Input/IClipboard.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>

#include "FakeInputSource.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>

struct FakeClipboard final : reality::core::IClipboard
{
    std::string GetText() override { return text; }
    void SetText(std::string_view value) override { text = value; }

    std::string text;
};

// A session over simulated devices, with the frame of an application.
struct ImGuiFixture
{
    FakeInputSource source;
    FakeClipboard clipboard;
    std::unique_ptr<reality::engine::ImGuiSession> session = MakeSession();
    reality::core::InputSystem input{session->GetInputSource()};
    reality::renderer::ImGuiProxy proxy;
    reality::engine::ImGuiFrameDesc desc{{1280, 720}, {1280, 720}, 1.0f / 60.0f};

    ImGuiFixture()
    {
        source.Push({.type = reality::core::InputEventType::FocusGained});
        source.Push({.type = reality::core::InputEventType::MouseWarped, .vector = {1000.0, 600.0}});
    }

    std::unique_ptr<reality::engine::ImGuiSession> MakeSession()
    {
        auto result = reality::engine::ImGuiSession::Create(source, clipboard);
        REQUIRE(result != nullptr);
        return result;
    }

    template <class Draw>
    void Frame(Draw&& draw)
    {
        input.Update();
        session->BeginFrame(desc);
        draw();
        session->EndFrame(proxy);
    }

    void Frame()
    {
        Frame([] {});
    }

    void Press(reality::core::Key key)
    {
        source.Push({.type = reality::core::InputEventType::KeyPressed, .key = key});
    }

    void Release(reality::core::Key key)
    {
        source.Push({.type = reality::core::InputEventType::KeyReleased, .key = key});
    }

    void Type(std::u32string_view text)
    {
        for (const char32_t character : text)
        {
            source.Push({.type = reality::core::InputEventType::TextEntered, .codepoint = character});
        }
    }

    void MoveMouse(double x, double y)
    {
        source.Push({.type = reality::core::InputEventType::MouseMoved, .vector = {x, y}});
    }

    void Button(reality::core::MouseButton button, bool isDown)
    {
        source.Push({.type = isDown ? reality::core::InputEventType::MouseButtonPressed
                                    : reality::core::InputEventType::MouseButtonReleased,
                     .mouseButton = button});
    }
};
