#pragma once

#include <RealityRenderCore/RDG/RdgPassId.h>

namespace reality::rendercore
{

// before must run before after: one of them writes something that the other one uses.
struct RdgDependency
{
    RdgPassId before = RdgPassId::Invalid;
    RdgPassId after = RdgPassId::Invalid;

    bool operator==(const RdgDependency&) const = default;
};

} // namespace reality::rendercore
