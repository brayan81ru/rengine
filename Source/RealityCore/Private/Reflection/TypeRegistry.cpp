#include <RealityCore/Reflection/TypeRegistry.h>

#include <RealityCore/Assert/Assert.h>

#include "Reflection/BuiltInTypes.h"

#include <cstdint>
#include <memory>
#include <unordered_map>

namespace reality::core
{

struct TypeRegistry::Impl
{
    // Each TypeInfo has its own allocation, so its address survives the growth of the containers.
    std::vector<std::unique_ptr<TypeInfo>> m_types; // In registration order.
    std::unordered_map<std::uint64_t, TypeInfo*> m_byId;
    std::unordered_map<std::type_index, TypeInfo*> m_byCppType;

    // Refused registrations. A builder still needs somewhere to write; nothing can find them.
    std::vector<std::unique_ptr<TypeInfo>> m_rejected;

    bool m_isFrozen = false;
};

TypeRegistry::TypeRegistry()
    : m_impl(std::make_unique<Impl>())
{
    BuiltInTypes::Register(*this);
}

TypeRegistry::~TypeRegistry() = default;

TypeInfo& TypeRegistry::Add(TypeInfo type)
{
    type.m_id = TypeId::FromName(type.m_name);

    const bool isOpen = !m_impl->m_isFrozen;
    // Covers a repeated name too: the id is its hash.
    const bool isNewName = !m_impl->m_byId.contains(type.m_id.m_value);
    const bool isNewCppType = !m_impl->m_byCppType.contains(type.m_cppType);
    const bool hasElement = (type.m_kind != TypeKind::Enum && type.m_kind != TypeKind::Vector
                             && type.m_kind != TypeKind::Array)
                            || type.m_elementType != nullptr;

    // Archives treat version 0 as corrupt data.
    const bool hasVersion = type.m_version != 0;

    REALITY_ASSERT_MSG(isOpen, "The registry is frozen");
    REALITY_ASSERT_MSG(isNewName, "The name of the type, or its hash, is already registered");
    REALITY_ASSERT_MSG(isNewCppType, "The C++ type is already registered");
    REALITY_ASSERT_MSG(hasElement, "The element or underlying type is not registered");
    REALITY_ASSERT_MSG(hasVersion, "The version of a type starts at 1");

    auto owned = std::make_unique<TypeInfo>(std::move(type));
    TypeInfo& stored = *owned;
    if (!(isOpen && isNewName && isNewCppType && hasElement && hasVersion))
    {
        m_impl->m_rejected.push_back(std::move(owned));
        return stored;
    }

    m_impl->m_types.push_back(std::move(owned));
    m_impl->m_byId.emplace(stored.m_id.m_value, &stored);
    m_impl->m_byCppType.emplace(stored.m_cppType, &stored);
    return stored;
}

void TypeRegistry::Freeze() noexcept
{
    m_impl->m_isFrozen = true;
}

bool TypeRegistry::IsFrozen() const noexcept
{
    return m_impl->m_isFrozen;
}

const TypeInfo* TypeRegistry::Find(TypeId id) const noexcept
{
    const auto found = m_impl->m_byId.find(id.m_value);
    return found != m_impl->m_byId.end() ? found->second : nullptr;
}

const TypeInfo* TypeRegistry::Find(std::type_index cppType) const noexcept
{
    const auto found = m_impl->m_byCppType.find(cppType);
    return found != m_impl->m_byCppType.end() ? found->second : nullptr;
}

const TypeInfo* TypeRegistry::FindByName(std::string_view name) const noexcept
{
    const TypeInfo* const type = Find(TypeId::FromName(name));
    // Another name may have the same hash.
    return type != nullptr && type->m_name == name ? type : nullptr;
}

std::vector<const TypeInfo*> TypeRegistry::GetAll() const
{
    std::vector<const TypeInfo*> types;
    types.reserve(m_impl->m_types.size());
    for (const std::unique_ptr<TypeInfo>& type : m_impl->m_types)
    {
        types.push_back(type.get());
    }
    return types;
}

} // namespace reality::core
