#pragma once

#include <RealityCore/Log/LogCategory.h>

// In a header: REALITY_DECLARE_LOG_CATEGORY(LogPhysics);
#define REALITY_DECLARE_LOG_CATEGORY(variable) extern ::reality::core::LogCategory variable

// In one .cpp: REALITY_DEFINE_LOG_CATEGORY(LogPhysics, "Physics", Info);
#define REALITY_DEFINE_LOG_CATEGORY(variable, name, level) \
    constinit ::reality::core::LogCategory variable{name, ::reality::core::LogLevel::level}
