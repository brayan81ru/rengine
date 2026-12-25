#pragma once

#include <RealityEditor/Inspector/IComponentInspector.h>

#include <string>

namespace reality::editor
{

// The tags as a list to add to and remove from, so that they stay sorted and without repetitions, as TagComponent needs.
// Of several entities with different tags, only that is said.
class TagComponentInspector final : public IComponentInspector
{
public:
    void Draw(const InspectorContext& context, const PropertyHandle& component) override;

private:
    std::string m_name; // While it is typed.
};

} // namespace reality::editor
