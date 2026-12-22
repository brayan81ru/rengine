#pragma once

#include <nvrhi/nvrhi.h>

#include <string>

namespace reality::rendercore
{

struct ShaderReflection;

// Checks that the binding layouts of a pipeline have what a shader uses. NVRHI does not, and without
// validation layers a mistake would be undefined behavior.
//
// Threads: safe from any thread.
class ShaderLayoutCheck
{
public:
    // Every problem, one per line, with the name, set and binding of the resource. Empty if there is none.
    // The rules are in PipelineLibrary::Request.
    static std::string Check(const ShaderReflection& shader, const nvrhi::BindingLayoutVector& layouts);
};

} // namespace reality::rendercore
