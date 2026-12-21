#pragma once

namespace reality::core
{

// Splits the type of a pointer to member into its class and the type of the member.
template <class T>
struct MemberPointerTraits;

template <class ClassType, class ValueType>
struct MemberPointerTraits<ValueType ClassType::*>
{
    using Class = ClassType;
    using Value = ValueType;
};

} // namespace reality::core
