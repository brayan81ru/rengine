#include <RealityEngine/Transform/LayerFile.h>
#include <RealityEngine/Transform/LayerRegistry.h>

#include <doctest/doctest.h>

#include <ostream>
#include <string>
#include <vector>

using namespace reality::engine;

TEST_CASE("Layers.ini gives the layers their names and reports the wrong lines")
{
    LayerRegistry layers;
    std::vector<std::string> errors;
    LayerFile::Read("[Layers]\n3 = Water\n64 = Far\nx = Y\n4 = Water\n", layers, errors);
    CHECK(errors.size() == 3);
    CHECK(layers.GetName(3) == "Water");

    LayerRegistry copy;
    errors.clear();
    LayerFile::Read(LayerFile::Write(layers), copy, errors);
    CHECK(errors.empty());
    CHECK(copy.GetName(0) == "Default");
    CHECK(copy.GetName(3) == "Water");
}
