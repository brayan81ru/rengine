#pragma once

#include <Import/ImportedModel.h>

namespace reality::cooker
{

class TangentGenerator
{
public:
    // MikkTSpace tangents for the corners whose source gave none.
    // Source: http://www.mikktspace.com/
    static bool Generate(ImportedModel& model);
};

} // namespace reality::cooker
