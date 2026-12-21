#include "ScopedAssertRecorder.h"

#include <RealityCore/Config/IniDocument.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("Ini: an unmodified document gives back the parsed bytes")
{
    const std::string texts[] = {
        "",
        "\n",
        "\xEF\xBB\xBF; c\r\n\r\n  [ A ]  \r\n key=  value  \r\nbroken\n[bad\nx = \"unterminated\n# end",
        std::string("a = \0\xFF\r\n\r", 9),
        "\xEF\xBB\xBF",
    };
    for (const std::string& text : texts)
    {
        CHECK(IniDocument::Parse(text).ToText() == text);
    }
}

TEST_CASE("Ini: sections, keys, quoting and repetitions")
{
    const IniDocument document = IniDocument::Parse("\xEF\xBB\xBFtop = 1\n"
                                                    "[A]\n"
                                                    "  k =  a b ; not a comment  \n"
                                                    "q = \" \\\"x\\\" \\\\ \\n\\r\\t \"\n"
                                                    "empty =\n"
                                                    "[B]\n"
                                                    "k = other\n"
                                                    "[A]\n"
                                                    "k = last\n");
    CHECK(document.GetMalformedLines().empty());
    CHECK(document.Find("", "top") == "1");
    CHECK(document.Find("A", "k") == "last");
    CHECK(document.Find("A", "q") == " \"x\" \\ \n\r\t ");
    CHECK(document.Find("A", "empty") == "");
    CHECK(document.Find("B", "k") == "other");
    CHECK_FALSE(document.Find("a", "k"));
    CHECK(document.HasSection("B"));
    CHECK(document.HasSection(""));
    CHECK_FALSE(document.HasSection("C"));
    const std::vector<IniDocument::Entry> entries = document.GetEntries("A");
    REQUIRE(entries.size() == 3u);
    CHECK(entries[0] == IniDocument::Entry{"k", "last"});
    CHECK(entries[1].first == "q");
    CHECK(entries[2].first == "empty");
}

TEST_CASE("Ini: malformed input is reported and ignored")
{
    const IniDocument document = IniDocument::Parse("[A]\n"
                                                    "no separator\n"
                                                    "= value\n"
                                                    "q = \"open\n"
                                                    "q = \"a\" tail\n"
                                                    "q = \"\\z\"\n"
                                                    "q = \"\\\n"
                                                    "u = \xC3\n"
                                                    "[]\n"
                                                    "hidden = 1\n"
                                                    "[Broken\n"
                                                    "leak = 1\n"
                                                    "[B]\n"
                                                    "k = 1\n");
    CHECK(document.GetMalformedLines() == std::vector<std::size_t>{2, 3, 4, 5, 6, 7, 8, 9, 11});
    CHECK(document.GetEntries("A").empty());
    CHECK_FALSE(document.Find("A", "hidden"));
    CHECK_FALSE(document.Find("", "leak"));
    CHECK(document.Find("B", "k") == "1");
}

TEST_CASE("Ini: Set edits only the value, keeping spacing, comments and line endings")
{
    IniDocument document = IniDocument::Parse("; head\r\n[A]\r\n  k   =   1   \r\n\r\n; about B\r\n[B]\r\nx=\r\ny =\r\nz=1\r\n");
    document.Set("A", "k", "2");
    document.Set("B", "x", "3");
    document.Set("B", "y", "5");
    document.Set("B", "z", "6");
    document.Set("A", "n", "4");
    CHECK(document.ToText() ==
          "; head\r\n[A]\r\n  k   =   2   \r\nn = 4\r\n\r\n; about B\r\n[B]\r\nx=3\r\ny = 5\r\nz=6\r\n");
}

TEST_CASE("Ini: Set creates sections and keys without section")
{
    IniDocument document = IniDocument::Parse("[A]\nk = 1");
    document.Set("B", "k", "2");
    document.Set("", "top", "0");
    CHECK(document.ToText() == "top = 0\n[A]\nk = 1\n\n[B]\nk = 2\n");

    IniDocument empty = IniDocument::Parse("");
    empty.Set("A", "k", "1");
    CHECK(empty.ToText() == "[A]\nk = 1\n");

    IniDocument marked = IniDocument::Parse("\xEF\xBB\xBF[A]\n");
    marked.Set("", "top", "0");
    CHECK(marked.ToText() == "\xEF\xBB\xBFtop = 0\n[A]\n");
    CHECK(marked.Remove("", "top"));
    CHECK(marked.ToText() == "\xEF\xBB\xBF[A]\n");
}

TEST_CASE("Ini: every value survives a write and a read")
{
    const std::string values[] = {"", " ", "  padded\t", "\"", "\"quoted\"", "a\nb\r\n", "back\\slash",
                                  " \\ \" ", "; # [x] = y", "ñandú 日本"};
    for (const std::string& value : values)
    {
        IniDocument document = IniDocument::Parse("");
        document.Set("A", "k", value);
        const IniDocument again = IniDocument::Parse(document.ToText());
        CHECK(again.GetMalformedLines().empty());
        CHECK(again.Find("A", "k") == value);
    }
}

TEST_CASE("Ini: Remove drops every occurrence of the key in its section only")
{
    IniDocument document = IniDocument::Parse("[A]\nk = 1\n; c\nk = 2\n[B]\nk = 3\n");
    CHECK(document.Remove("A", "k"));
    CHECK_FALSE(document.Remove("A", "k"));
    CHECK(document.ToText() == "[A]\n; c\n[B]\nk = 3\n");
}

TEST_CASE("Ini: Set refuses what could not be read back")
{
    const ScopedAssertRecorder asserts;
    IniDocument document = IniDocument::Parse("[A]\n");
    document.Set("A\n", "k", "1");
    document.Set(" A", "k", "1");
    for (const char* key : {"", "a=b", "[k", ";k", "#k", " k", "k\r"})
    {
        document.Set("A", key, "1");
    }
    document.Set("A", "k", std::string("\0", 1));
    document.Set("A", "k", "\xFF");
    CHECK(asserts.GetCount() == 11u);
    CHECK(document.ToText() == "[A]\n");
}
