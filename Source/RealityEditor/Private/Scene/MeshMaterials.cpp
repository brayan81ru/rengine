#include "MeshMaterials.h"

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <vector>

namespace reality::editor
{

void MeshMaterials::Write(PropertyEditSession& session, const PropertyHandle& materials, std::uint32_t slot,
                          core::AssetId material)
{
    session.Begin(materials, "Set Material");
    for (const PropertyObject object : materials.GetObjects())
    {
        const PropertyValue value = materials.GetSource().Read(object, materials.GetAddress());
        std::vector<core::AssetId>* const slots = value.Get<std::vector<core::AssetId>>();
        if (slots == nullptr)
        {
            continue;
        }
        if (slot >= slots->size())
        {
            slots->resize(slot + 1);
        }
        (*slots)[slot] = material;
        while (!slots->empty() && slots->back().m_value == 0)
        {
            slots->pop_back();
        }
        static_cast<void>(session.Set(object, value));
    }
    session.Finish();
}

} // namespace reality::editor
