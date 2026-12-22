#include <RealityCore/Reflection/PropertyPath.h>

#include <RealityCore/Reflection/PropertyTarget.h>
#include <RealityCore/Reflection/TypeInfo.h>

#include <cstddef>

namespace reality::core
{

PropertyTarget PropertyPath::Find(const TypeInfo& type, void* object, std::string_view path) noexcept
{
    PropertyTarget target{&type, object};
    for (std::size_t start = 0;;)
    {
        const std::size_t dot = path.find('.', start);
        const std::string_view name =
            path.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start);
        if (target.m_type->m_kind != TypeKind::Struct)
        {
            return {};
        }
        const PropertyInfo* found = nullptr;
        for (const PropertyInfo& property : target.m_type->m_properties)
        {
            if (!property.m_isDeprecated && property.m_name == name)
            {
                found = &property;
                break;
            }
        }
        if (found == nullptr)
        {
            return {};
        }
        target = {found->m_type, found->GetPointer(target.m_value)};
        if (dot == std::string_view::npos)
        {
            return target;
        }
        start = dot + 1;
    }
}

} // namespace reality::core
