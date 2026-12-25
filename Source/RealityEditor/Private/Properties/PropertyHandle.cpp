#include <RealityEditor/Properties/PropertyHandle.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/ValueComparer.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <algorithm>
#include <cstring>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

// The bits of PropertyReading::m_mixedComponents that tell them apart.
std::uint8_t Difference(const PropertyValue& a, const PropertyValue& b) noexcept
{
    const core::TypeInfo& type = *a.m_type;
    if (type.m_kind != core::TypeKind::Vector)
    {
        return core::ValueComparer::AreEqual(type, a.m_value, b.m_value) ? 0 : 1;
    }
    const std::size_t size = type.m_elementType->m_size;
    std::uint8_t mask = 0;
    for (std::uint32_t i = 0; i < type.m_elementCount; ++i)
    {
        if (std::memcmp(static_cast<const std::byte*>(a.m_value) + i * size,
                        static_cast<const std::byte*>(b.m_value) + i * size, size)
            != 0)
        {
            mask = static_cast<std::uint8_t>(mask | (1u << std::min(i, 7u)));
        }
    }
    return mask;
}

} // namespace

PropertyHandle::PropertyHandle(IPropertySource& source, std::vector<PropertyObject> objects, PropertyAddress address)
    : m_source(&source)
    , m_objects(std::make_shared<const std::vector<PropertyObject>>(std::move(objects)))
    , m_address(std::move(address))
{
    REALITY_ASSERT(!m_objects->empty());
}

PropertyHandle PropertyHandle::GetChild(std::string_view name) const
{
    PropertyHandle child = *this;
    if (!child.m_address.m_path.empty())
    {
        child.m_address.m_path += '.';
    }
    child.m_address.m_path += name;
    return child;
}

PropertyDescription PropertyHandle::Describe() const
{
    return m_source->Describe(m_address);
}

PropertyReading PropertyHandle::Read() const
{
    PropertyReading reading;
    for (const PropertyObject object : *m_objects)
    {
        PropertyValue value = m_source->Read(object, m_address);
        if (!value)
        {
            return {};
        }
        if (!reading.m_value)
        {
            reading.m_value = std::move(value);
        }
        else
        {
            reading.m_mixedComponents =
                static_cast<std::uint8_t>(reading.m_mixedComponents | Difference(reading.m_value, value));
        }
    }
    return reading;
}

bool PropertyHandle::IsModified() const
{
    const PropertyValue standard = m_source->ReadDefault(m_address);
    return standard && std::ranges::any_of(*m_objects, [this, &standard](PropertyObject object) {
               const PropertyValue value = m_source->Read(object, m_address);
               return value && !core::ValueComparer::AreEqual(*value.m_type, value.m_value, standard.m_value);
           });
}

bool PropertyHandle::IsReadOnly() const
{
    // A property is read only also if what contains it is.
    PropertyAddress address = m_address;
    for (;;)
    {
        if (const PropertyDescription description = m_source->Describe(address))
        {
            const auto found = description.m_metadata->find(core::PropertyMetadata::kReadOnly);
            if (found != description.m_metadata->end())
            {
                if (const bool* const flag = std::get_if<bool>(&found->second); flag != nullptr && *flag)
                {
                    return true;
                }
            }
        }
        if (address.m_path.empty())
        {
            break;
        }
        const std::size_t dot = address.m_path.rfind('.');
        address.m_path.resize(dot == std::string::npos ? 0 : dot);
    }
    return std::ranges::any_of(*m_objects,
                               [this](PropertyObject object) { return m_source->IsReadOnly(object, m_address); });
}

bool operator==(const PropertyHandle& a, const PropertyHandle& b)
{
    return a.m_source == b.m_source && *a.m_objects == *b.m_objects && a.m_address == b.m_address;
}

} // namespace reality::editor
