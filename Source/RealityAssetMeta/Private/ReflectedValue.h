#pragma once

namespace reality::core
{
struct TypeInfo;
}

namespace reality::assetmeta
{

// Copies a reflected value. source and target: of that type.
class ReflectedValue
{
public:
    ReflectedValue() = delete;

    static void Copy(const core::TypeInfo& type, void* target, const void* source);
};

} // namespace reality::assetmeta
