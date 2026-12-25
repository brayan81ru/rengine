#pragma once

#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyObject.h>
#include <RealityEditor/Properties/PropertyReading.h>

#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace reality::editor
{

class IPropertySource;

// A property in one or several objects, which may be kept between frames: it has only ids and names. If the objects die, it
// reads nothing.
//
// It only reads. To change the property, PropertyEditSession, so that nothing escapes from the undo.
//
// A value type, cheap to copy. The source must outlive it. Threads: the Game Thread.
class PropertyHandle
{
public:
    // objects: not empty (asserted), the active one first.
    PropertyHandle(IPropertySource& source, std::vector<PropertyObject> objects, PropertyAddress address);

    IPropertySource& GetSource() const noexcept { return *m_source; }
    std::span<const PropertyObject> GetObjects() const noexcept { return *m_objects; }
    const PropertyAddress& GetAddress() const noexcept { return m_address; }

    // Of a property of the struct that this one is.
    PropertyHandle GetChild(std::string_view name) const;

    PropertyDescription Describe() const;

    // Compared with core::ValueComparer, by its bits.
    PropertyReading Read() const;

    // Whether some object has another value than IPropertySource::ReadDefault.
    bool IsModified() const;

    // If it is so for some object, or by its metadata.
    bool IsReadOnly() const;

    // Same source, objects and address: the same field in another frame.
    friend bool operator==(const PropertyHandle& a, const PropertyHandle& b);

private:
    IPropertySource* m_source;
    std::shared_ptr<const std::vector<PropertyObject>> m_objects; // Shared by the children.
    PropertyAddress m_address;
};

} // namespace reality::editor
