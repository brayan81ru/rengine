#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryMacros.h>
#include <RealityEngine/Console/Console.h>
#include <RealityEngine/Console/ConsoleArguments.h>
#include <RealityEngine/Console/ConsoleView.h>

#include "ImGuiFixture.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <imgui.h>

#include <string>
#include <thread>
#include <vector>

using namespace reality::core;
using namespace reality::engine;

namespace
{

REALITY_DEFINE_LOG_CATEGORY(LogConsoleTest, "ConsoleTest", Info);

struct ConsoleFixture
{
    CVarRegistry cvars;
    CVar<std::int32_t> number{"test.Number", 1, "A number for the console.", CVarFlags::None, cvars};
    CVar<std::int32_t> other{"test.Nothing", 0, "Another one.", CVarFlags::None, cvars};
    CVar<std::string> text{"test.Text", "none", "A text.", CVarFlags::None, cvars};
    CVar<bool> fixed{"test.Fixed", false, "Only at startup.", CVarFlags::StartupOnly, cvars};
    Console console{cvars};

    bool Contains(std::string_view part) const
    {
        for (const ConsoleLine& line : console.GetOutput().GetLines())
        {
            if (line.text.find(part) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    const ConsoleLine& Last() const { return console.GetOutput().GetLines().back(); }
};

} // namespace

TEST_CASE("Console: words and quotes")
{
    const auto parsed = ConsoleArguments::Parse("  name first \"second \\\"one\\\" \\\\\" thi\"rd  ");
    REQUIRE(parsed);
    CHECK(parsed->name == "name");
    CHECK(parsed->values == std::vector<std::string>{"first", "second \"one\" \\", "thi\"rd"});
    CHECK(parsed->rest == "first \"second \\\"one\\\" \\\\\" thi\"rd");
    CHECK_FALSE(ConsoleArguments::Parse("name \"open"));
    CHECK_FALSE(ConsoleArguments::Parse(" \t "));
}

TEST_CASE("Console: CVars are shown, set, reset and explained")
{
    ConsoleFixture f;
    f.console.Execute("test.Number");
    CHECK(f.Contains("test.Number = 1 (default, default 1)"));
    f.console.Execute("test.Number 5");
    CHECK(f.number.Get() == 5);
    CHECK(f.Last().text == "test.Number = 5");
    f.console.Execute("test.Number five");
    CHECK(f.Last().level == LogLevel::Error);
    CHECK(f.number.Get() == 5);
    f.console.Execute("reset test.Number");
    CHECK(f.number.Get() == 1);
    f.console.Execute("test.Text \"a b \\\"c\"");
    CHECK(f.text.Get() == "a b \\\"c");
    f.console.Execute("test.Fixed true");
    CHECK_FALSE(f.fixed.Get());
    CHECK(f.Last().text.find("StartupOnly") != std::string::npos);
    f.console.Execute("find NUMBER");
    CHECK(f.Contains("A number for the console."));
    f.console.Execute("help test.Text");
    CHECK(f.Contains("A text."));
    f.console.Execute("missing 1");
    CHECK(f.Last().level == LogLevel::Error);
    f.console.Execute("test.Text \"open");
    CHECK(f.Last().level == LogLevel::Error);
    f.console.Execute("clear");
    CHECK(f.console.GetOutput().GetLines().empty());
}

TEST_CASE("Console: commands of the application")
{
    ConsoleFixture f;
    std::string received;
    CHECK(f.console.GetCommands().Add({"app.echo", "app.echo <text>", [&](const ConsoleArguments& arguments, ConsoleOutput&) {
                                           received = arguments.rest;
                                       }}));
    f.console.Execute("app.echo hello world");
    CHECK(received == "hello world");
    {
        const ScopedAssertRecorder asserts;
        CHECK_FALSE(f.console.GetCommands().Add({"test.Number", "", [](const ConsoleArguments&, ConsoleOutput&) {}}));
        CHECK_FALSE(f.console.GetCommands().Add({"bad name", "", [](const ConsoleArguments&, ConsoleOutput&) {}}));
        CHECK(asserts.GetCount() == 2);
    }
    CHECK(f.console.GetCommands().Remove("app.echo"));
    CHECK_FALSE(f.console.GetCommands().Remove("app.echo"));
}

TEST_CASE("Console: completion with none, one and several candidates")
{
    ConsoleFixture f;
    CHECK(f.console.Complete("zzz") == "zzz");
    CHECK(f.console.Complete("help ") == "help ");
    CHECK(f.console.Complete("help test.te") == "help test.Text");
    const std::size_t lines = f.console.GetOutput().GetLines().size();
    CHECK(f.console.Complete("TEST.N") == "test.N");
    CHECK(f.console.GetOutput().GetLines().size() == lines + 2);
    CHECK(f.console.Complete("test.N") == "test.Nothing");
    CHECK(f.console.Complete("test.Nothing") == "test.Number");
    CHECK(f.console.Complete("test.Number") == "test.Nothing");
    CHECK(f.console.GetOutput().GetLines().size() == lines + 2);
}

TEST_CASE("Console: history")
{
    ConsoleHistory history(2);
    CHECK(history.GetPrevious("draft") == "draft");
    history.Add("one");
    history.Add("two");
    history.Add("two");
    history.Add("");
    history.Add("three");
    CHECK(history.GetPrevious("dr") == "three");
    CHECK(history.GetPrevious("three") == "two");
    CHECK(history.GetPrevious("two") == "two");
    CHECK(history.GetNext("two") == "three");
    CHECK(history.GetNext("three") == "dr");
    CHECK(history.GetNext("dr") == "dr");
}

TEST_CASE("Console: output splits lines, replaces bad UTF-8 and drops the oldest")
{
    ConsoleOutput output(3);
    output.Add(LogLevel::Info, "a\r\nb\n");
    CHECK(output.GetLines().size() == 2);
    output.Add(LogLevel::Info, "ni\xC3\xB1o \xFF\xC3");
    CHECK(output.GetLines().back().text == "ni\xC3\xB1o \xEF\xBF\xBD\xEF\xBF\xBD");
    output.Add(LogLevel::Info, "d");
    CHECK(output.GetLines().size() == 3);
    CHECK(output.GetLines().front().text == "b");
    CHECK(output.GetAddedCount() == 4);
}

TEST_CASE("Console: the log of other threads arrives in Update")
{
    ConsoleFixture f;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
    {
        threads.emplace_back([t] {
            for (int i = 0; i < 25; ++i)
            {
                REALITY_LOG(LogConsoleTest, Warning, "thread {} line {}", t, i);
            }
        });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    f.console.Update();
    CHECK(f.console.GetOutput().GetLines().size() == 100);
    CHECK(f.Contains("ConsoleTest: thread 3 line 24"));
}

namespace
{

// The frame of an application with the console, and a window that could take the focus.
struct ViewFixture : ImGuiFixture, ConsoleFixture
{
    ConsoleView view{console};
    int changes = 0;
    reality::core::CVarSubscription subscription =
        cvars.Subscribe(number, [this](const ICVar&) { ++changes; });

    void Run(int frames = 1)
    {
        for (int i = 0; i < frames; ++i)
        {
            Frame([this] {
                view.Draw();
                cvars.DispatchChanges();
                ImGui::Begin("Other", nullptr, ImGuiWindowFlags_NoFocusOnAppearing);
                ImGui::End();
            });
        }
    }

    void Tap(Key key)
    {
        Press(key);
        Release(key);
        Run(3);
    }

    void Open()
    {
        Press(Key::GraveAccent);
        Type(U"`");
        Release(Key::GraveAccent);
        Run(4);
    }

    void Write(std::u32string_view line)
    {
        Type(line);
        Run(3);
    }
};

} // namespace

TEST_CASE("Console view: a CVar changes in the same frame, and the key above Tab writes nothing")
{
    ViewFixture f;
    f.Run(2);
    f.Open();
    REQUIRE(f.view.IsOpen());
    CHECK(f.session->WantsKeyboard());

    f.Write(U"test.Number 7");
    f.Press(Key::Enter);
    f.Run();
    CHECK(f.number.Get() == 7);
    CHECK(f.changes == 1);
    CHECK(f.Contains("> test.Number 7"));
    CHECK_FALSE(f.Contains("> `"));
    f.Release(Key::Enter);
    f.Run(3);

    // It keeps the focus for the next line, which goes through history and completion.
    CHECK(f.session->WantsKeyboard());
    f.Tap(Key::Up);
    f.Tap(Key::Enter);
    CHECK(f.Contains("test.Number = 7"));
    f.Write(U"test.Te");
    f.Tap(Key::Tab);
    f.Write(U" done");
    f.Tap(Key::Enter);
    CHECK(f.text.Get() == "done");
    f.Write(U"test.Text ni\u00F1o \u20AC");
    f.Tap(Key::Enter);
    CHECK(f.text.Get() == "ni\xC3\xB1o \xE2\x82\xAC");
}

TEST_CASE("Console view: Escape and the key above Tab close it and give the keyboard back")
{
    ViewFixture f;
    f.Run(2);
    for (const Key key : {Key::Escape, Key::GraveAccent})
    {
        CAPTURE(static_cast<int>(key));
        f.Open();
        REQUIRE(f.view.IsOpen());
        f.Write(U"test.Number 9");
        f.Press(key);
        if (key == Key::GraveAccent)
        {
            f.Type(U"`");
        }
        f.Release(key);
        f.Run(4);
        CHECK_FALSE(f.view.IsOpen());
        CHECK_FALSE(f.session->WantsKeyboard());
        CHECK_FALSE(f.input.IsKeyDown(key));
        f.Press(Key::W);
        f.Run();
        CHECK(f.input.IsKeyDown(Key::W));
        f.Release(Key::W);
        f.Run(2);
    }

    // The line was kept, without the character of the key.
    f.Open();
    f.Tap(Key::Enter);
    CHECK(f.Contains("> test.Number 9test.Number 9"));
}

TEST_CASE("Console view: closed from code, or disabled, it releases the focus")
{
    ViewFixture f;
    f.Run(2);
    f.view.SetOpen(true);
    f.Run(3);
    CHECK(f.session->WantsKeyboard());
    f.view.SetOpen(false);
    f.Run(3);
    CHECK_FALSE(f.session->WantsKeyboard());

    CVarRegistry& global = CVarRegistry::Get();
    global.SetFromText("sys.Console.Enabled", "false", CVarLayer::Runtime);
    f.Open();
    CHECK_FALSE(f.view.IsOpen());
    global.Clear("sys.Console.Enabled", CVarLayer::Runtime);
}

TEST_CASE("Console view: many lines, long ones too, and scrolled up")
{
    ViewFixture f;
    for (int i = 0; i < 1200; ++i)
    {
        REALITY_LOG(LogConsoleTest, Info, "line {} {}", i, std::string(i % 100 == 0 ? 400 : 1, 'x'));
    }
    f.view.SetOpen(true);
    f.Run(4);
    CHECK(f.console.GetOutput().GetLines().size() == 1000);
    CHECK_FALSE(f.proxy.draws.empty());
    CHECK(f.proxy.vertices.size() < 20000);
}
