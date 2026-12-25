#pragma once

#include <RealityEditor/Properties/PropertyObject.h>

#include <string>

namespace reality::editor
{

struct PropertyAddress;

// The values that an object gives by itself or inherits from somewhere: the layers of the settings of an asset now, and the
// members of a prefab (Ticket E.18). PropertyTree draws a check box in the rows where CanOverride is true.
//
// A value that is inherited is read only (IPropertySource::IsReadOnly): it is overridden first, and then edited. So
// PropertyCommand never has to know if the value existed, and undoing leaves exactly what there was.
//
// Ownership: whoever has the document; often the IPropertySource itself. Threads: the Game Thread.
class IPropertyOverrides
{
public:
    virtual ~IPropertyOverrides() = default;

    IPropertyOverrides(const IPropertyOverrides&) = delete;
    IPropertyOverrides& operator=(const IPropertyOverrides&) = delete;

    // Not in a struct with properties, whose leaves have it.
    virtual bool CanOverride(PropertyObject object, const PropertyAddress& address) const = 0;
    virtual bool IsOverridden(PropertyObject object, const PropertyAddress& address) const = 0;

    // true: with the inherited value, so nothing changes yet. false: forgets the value and inherits again.
    // It does not record the undo: PropertyOverrideCommand does.
    virtual void SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden) = 0;

    // Where the value comes from, to tell the user. Empty: nothing to say.
    virtual std::string GetOrigin(PropertyObject, const PropertyAddress&) const { return {}; }

    // Why what is used differs from what the layers say, such as a limit of a profile. Empty: it does not.
    virtual std::string GetLimit(PropertyObject, const PropertyAddress&) const { return {}; }

protected:
    IPropertyOverrides() = default;
};

} // namespace reality::editor
