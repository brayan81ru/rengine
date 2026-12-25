#pragma once

#include <RealityCore/Material/MaterialParameterDesc.h>

namespace reality::assetmeta
{

// A public parameter of a material graph: the nodes "Parameter.*" read it by its name, any number of them, and the
// instances of the material change it without compiling anything.
//
// It is the description that the generated shader will have. m_name is an HLSL identifier. m_metadata: only the keys of
// core::PropertyMetadata that docs/formats/rmatgraph.md lists; kOrder is not one of them, because the order of the list
// is the one of the editor.
struct MaterialGraphParameter
{
    core::MaterialParameterDesc m_desc{};

    friend bool operator==(const MaterialGraphParameter& a, const MaterialGraphParameter& b)
    {
        return a.m_desc.m_name == b.m_desc.m_name && a.m_desc.m_type == b.m_desc.m_type &&
               a.m_desc.m_defaultValue == b.m_desc.m_defaultValue && a.m_desc.m_metadata == b.m_desc.m_metadata;
    }
};

} // namespace reality::assetmeta
