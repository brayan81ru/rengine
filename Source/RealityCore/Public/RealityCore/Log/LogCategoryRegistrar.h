#pragma once

#include <RealityCore/Log/LogCategory.h>
#include <RealityCore/Log/LogCategoryRegistry.h>

namespace reality::core
{

// Adds a category with static storage duration to LogCategoryRegistry.
// Kept apart from LogCategory so that the latter stays constant initialized.
class LogCategoryRegistrar
{
public:
    explicit LogCategoryRegistrar(LogCategory& category) noexcept { LogCategoryRegistry::Add(category); }
};

} // namespace reality::core
