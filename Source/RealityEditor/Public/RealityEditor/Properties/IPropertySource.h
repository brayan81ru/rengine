#pragma once

#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyObject.h>
#include <RealityEditor/Properties/PropertyValue.h>
#include <RealityEditor/Properties/PropertyWriteResult.h>

#include <cstdint>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::editor
{

struct PropertyAddress;

// Where the values that the editor shows come from: inspectors, undo and multiple selection only know this. One for each
// kind of owner; the components of scripts (Ticket E.24) and the materials (Ticket E.19) will be others.
//
// It finds the object in every call, by its id, and keeps no pointer to it.
//
// Ownership: whoever has the document. It outlives the handles and the commands of undo that use it.
// Threads: the Game Thread.
class IPropertySource
{
public:
    static constexpr std::uint8_t kAllComponents = 0xFF;

    virtual ~IPropertySource() = default;

    IPropertySource(const IPropertySource&) = delete;
    IPropertySource& operator=(const IPropertySource&) = delete;

    // The one of the types that it gives, frozen, to archive the values.
    virtual const core::TypeRegistry& GetTypes() const noexcept = 0;

    virtual PropertyDescription Describe(const PropertyAddress& address) const = 0;

    // A new copy. Empty if the object does not have it. Reading never marks anything as changed.
    virtual PropertyValue Read(PropertyObject object, const PropertyAddress& address) const = 0;

    // The value that a new object has. Empty if there is no such property.
    virtual PropertyValue ReadDefault(const PropertyAddress& address) const = 0;

    // The only way to change it, which also tells whoever must know. value: of the type of the property (asserted).
    // components: in a Vector, bit i writes only the scalar i; other kinds are written whole.
    //
    // It does not record the undo: call it through PropertyEditSession or a command.
    virtual PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                                      std::uint8_t components = kAllComponents) = 0;

    // For this object, besides PropertyMetadata::kReadOnly.
    virtual bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const = 0;

protected:
    IPropertySource() = default;
};

} // namespace reality::editor
