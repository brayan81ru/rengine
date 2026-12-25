#include <RealityRHI/Device/PipelineCreationBan.h>

#include <cstdint>

namespace reality::rhi
{

namespace
{

thread_local std::uint32_t t_bans = 0;

} // namespace

PipelineCreationBan::PipelineCreationBan() noexcept
{
    ++t_bans;
}

PipelineCreationBan::~PipelineCreationBan()
{
    --t_bans;
}

bool PipelineCreationBan::IsActive() noexcept
{
    return t_bans != 0;
}

} // namespace reality::rhi
