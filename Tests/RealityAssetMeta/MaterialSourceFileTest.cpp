#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityAssetMeta/Material/MaterialSourceFile.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.
#include <string>
#include <vector>

using namespace reality::assetmeta;
using reality::core::MaterialAddressMode;
using reality::core::MaterialBlendMode;
using reality::core::MaterialFilter;

namespace
{

void CheckRoundTrip(const MaterialSource& source)
{
    const std::string text = MaterialSourceFile::Write(source);
    CAPTURE(text);
    std::vector<std::string> errors;
    const auto read = MaterialSourceFile::Read(text, source.m_isInstance, errors);
    REQUIRE(read.has_value());
    CHECK(errors.empty());
    CHECK(*read == source);
    CHECK(MaterialSourceFile::Write(*read) == text);
}

} // namespace

TEST_CASE("A .rmaterial and a .rmatinst are read back as they were written")
{
    MaterialSource master;
    master.m_shader = "Core_PBR";
    master.m_blendMode = MaterialBlendMode::Masked;
    master.m_twoSided = true;
    master.m_alphaCutoff = 0.1f;
    master.m_options = {{"MATERIAL_LEVELS", 2}};
    master.m_parameters = {{"RoughnessFactor", {0.3f}, 1}, {"BaseColorFactor", {1.0f, 0.5f, 0.0f, 1.0f}, 4}};
    master.m_textures = {{"BaseColorTexture", "Textures/Wood.dds"},
                         {"NormalTexture", "Textures/Wood.dds", MaterialAddressMode::ClampToEdge,
                          MaterialAddressMode::MirroredRepeat, MaterialFilter::Nearest, 1}};
    CheckRoundTrip(master);

    MaterialSource instance;
    instance.m_isInstance = true;
    instance.m_parent = "Materials/Wood.rmat";
    instance.m_alphaCutoff = 0.6f;
    instance.m_parameters = {{"EmissiveFactor", {1.0f, 2.0f, 3.0f}, 3}};
    CheckRoundTrip(instance);
}

TEST_CASE("A wrong material source says its key")
{
    std::vector<std::string> errors;
    CHECK_FALSE(MaterialSourceFile::Read(R"({"shader": "Core_PBR", "colour": 1})", false, errors).has_value());
    REQUIRE(errors.size() == 1);
    CHECK(errors.front().find("\"colour\"") != std::string::npos);
}
