#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

namespace reality::engine
{

// Where the root of a fragment was. See SceneFragment and SiblingOrder.
struct FragmentPlace
{
    SceneEntityId m_root;
    SceneEntityId m_parent; // Zero if it had none.
    SceneEntityId m_next; // The sibling after it. Zero if it was the last one. It may be another root of the fragment.
};

} // namespace reality::engine
