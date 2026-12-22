#include "CookFixture.h"
#include "TestModels.h"

#include <Output/AssetPathRegistry.h>
#include <Output/LogicalPath.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using reality::cooker::AssetPathRegistry;
using reality::cooker::CookReport;
using reality::cooker::LogicalPath;

namespace
{

constexpr const char* kTriangle = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";

} // namespace

TEST_CASE("Logical paths follow the rules of the format")
{
    CHECK(LogicalPath::IsValid("Characters/Hero 2.rmesh"));
    for (const char* path : {"", "/a", "a/", "a//b", ".", "..", "a/../b", "a./b", "a /b", "a.", "a\\b", "a:b", "a*b",
                             "a?b", "a\"b", "a<b", "a>b", "a|b", "a\tb", "\xC3\xB1.rmesh"})
    {
        CAPTURE(path);
        CHECK_FALSE(LogicalPath::IsValid(path));
    }
}

TEST_CASE("Repeated paths and paths that differ only in case are refused")
{
    AssetPathRegistry registry;
    CookReport report;
    CHECK(registry.Add("Dir/Hero.rmesh", report));
    CHECK_FALSE(registry.Add("Dir/Hero.rmesh", report));
    CHECK_FALSE(registry.Add("Dir/hero.rmesh", report));
    CHECK_FALSE(registry.Add("dir/Other.rmesh", report));
    CHECK_FALSE(registry.Add("Dir/Hero.rmesh/Body.rmat", report));
    CHECK_FALSE(registry.Add("DIR", report));
    CHECK(registry.Add("Dir/Hero/Body.rmat", report));
    CHECK(report.GetErrors().size() == 5);
}

TEST_CASE("Material names become valid and distinct file names")
{
    std::vector<std::string> used;
    CHECK(LogicalPath::UniqueFileName("Body", 0, used) == "Body");
    CHECK(LogicalPath::UniqueFileName("body", 1, used) == "body_2");
    CHECK(LogicalPath::UniqueFileName("BODY", 2, used) == "BODY_3");
    CHECK(LogicalPath::UniqueFileName("", 3, used) == "Material3");
    CHECK(LogicalPath::UniqueFileName("a/b:\xC3\xB1.. ", 4, used) == "a_b__");
    CHECK(LogicalPath::UniqueFileName("Aux", 5, used) == "_Aux");
}

TEST_CASE("Two sources that would write the same asset fail and nothing is written")
{
    CookFixture fixture;
    fixture.Write("Hero.glb", TestModels::Quad());
    fixture.Write("Hero.obj", kTriangle);
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("Hero.rmesh") != std::string::npos);
    CHECK(fixture.ReadOutput().empty());
}

TEST_CASE("Sources whose assets differ only in case fail")
{
    CookFixture fixture;
    fixture.Write("HERO.glb", TestModels::Quad());
    fixture.Write("hero.obj", kTriangle);
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("differ only in case") != std::string::npos);
}

TEST_CASE("A source file whose name is not ASCII fails with a clear message")
{
    CookFixture fixture;
    fixture.Write("\xC3\xB1.obj", kTriangle);
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("not a valid asset path") != std::string::npos);
}

TEST_CASE("A source directory without models fails")
{
    CookFixture fixture;
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("no model nor image") != std::string::npos);
}
