#include "MemoryLogSink.h"
#include "ScopedLogSink.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/LogCategoryCVars.h>
#include <RealityCore/Log/CoreLogCategories.h>

#include <doctest/doctest.h>

#include <memory>
#include <vector>

using namespace reality::core;

TEST_CASE("LogCategoryCVars: each category level follows its CVar")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    const LogLevel original = LogCore.GetMinLevel();
    {
        CVarRegistry registry;
        const std::vector<CVarAssignment> assignments = {{"sys.Log.Core.Level", "Error"}};
        registry.ReplaceLayer(CVarLayer::Project, assignments);
        const LogCategoryCVars cvars(registry);
        CHECK(LogCore.GetMinLevel() == LogLevel::Error);

        registry.SetFromText("sys.Log.Core.Level", "Trace", CVarLayer::Runtime);
        CHECK(LogCore.GetMinLevel() == LogLevel::Error);
        registry.DispatchChanges();
        CHECK(LogCore.GetMinLevel() == LogLevel::Trace);

        registry.SetFromText("sys.Log.Core.Level", "Loud", CVarLayer::Runtime);
        registry.DispatchChanges();
        CHECK(LogCore.GetMinLevel() == LogLevel::Trace);
        CHECK(sink->m_entries.size() == 1u);
    }
    LogCore.SetMinLevel(original);
}
