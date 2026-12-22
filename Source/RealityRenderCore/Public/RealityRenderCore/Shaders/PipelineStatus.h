#pragma once

#include <cstdint>

namespace reality::rendercore
{

// State of a pipeline of PipelineLibrary.
enum class PipelineStatus : std::uint8_t
{
    Pending, // Never created yet: a worker is on it. Only with PipelineCreationMode::Background.
    Ready, // Also while a new version is being created.
    Failed // The reason was logged. Only PipelineLibrary::Recreate tries again.
};

} // namespace reality::rendercore
