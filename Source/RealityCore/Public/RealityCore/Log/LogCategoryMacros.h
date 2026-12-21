#pragma once

#include <RealityCore/Log/LogCategory.h>
#include <RealityCore/Log/LogCategoryRegistrar.h>

// In a header: REALITY_DECLARE_LOG_CATEGORY(LogPhysics);
#define REALITY_DECLARE_LOG_CATEGORY(variable) extern ::reality::core::LogCategory variable

// In one .cpp, at namespace scope: REALITY_DEFINE_LOG_CATEGORY(LogPhysics, "Physics", Info);
// The variable name must be unqualified. The category name becomes part of a CVar name (see
// LogCategoryCVars), so use only ASCII letters, digits and '_'.
#define REALITY_DEFINE_LOG_CATEGORY(variable, name, level)                                \
    constinit ::reality::core::LogCategory variable{name, ::reality::core::LogLevel::level}; \
    [[maybe_unused]] static const ::reality::core::LogCategoryRegistrar variable##Registrar{variable}
