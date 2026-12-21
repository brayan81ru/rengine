#pragma once

#include <RealityCore/CVar/CVarFlags.h>
#include <RealityCore/CVar/CVarLayer.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarValue.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace reality::core
{

class ICVar;

// State the registry keeps for one registered CVar: a value per layer, the subscribers and the
// last value they were told about. Not synchronized: protected by the registry lock.
class CVarEntry
{
public:
    static constexpr std::size_t kLayerCount = static_cast<std::size_t>(CVarLayer::Runtime) + 1;

    struct Subscriber
    {
        std::uint64_t m_id = 0;
        // Shared so that a running callback survives the destruction of its own subscription.
        std::shared_ptr<CVarRegistry::Callback> m_callback;
    };

    // Takes the default value of the CVar as the Default layer.
    explicit CVarEntry(ICVar& cvar);

    // Whether the flags let a layer be set or cleared. Never for Default.
    static bool IsLayerAllowed(CVarFlags flags, CVarLayer layer) noexcept;

    ICVar& GetCVar() const noexcept { return *m_cvar; }

    // Sets, or clears when empty, the value of a layer. The type must match the CVar.
    // Returns the new effective value if it changed, nullptr otherwise.
    const CVarValue* SetLayer(CVarLayer layer, std::optional<CVarValue> value);

    const std::optional<CVarValue>& GetLayer(CVarLayer layer) const noexcept;
    const CVarValue& GetEffectiveValue() const noexcept;
    CVarLayer GetActiveLayer() const noexcept;

    // True if the effective value differs from the acknowledged one, which it then becomes.
    bool AcknowledgeChange();

    // True while the entry waits in the list of changes of the registry.
    bool m_isDirty = false;
    std::vector<Subscriber> m_subscribers;

private:
    ICVar* m_cvar;
    std::array<std::optional<CVarValue>, kLayerCount> m_layers;
    CVarValue m_acknowledged;
};

} // namespace reality::core
