#pragma once

#include <RealityEditor/Commands/IEditCommand.h>

#include <cstddef>
#include <utility>

namespace reality::editor
{

// Changes a whole value of a document: for small data that changes shape, such as a list of names or of profiles, where a
// command for each operation would not pay. A value of a property is a PropertyCommand.
//
// target: a member of the document, which outlives its UndoHistory. It already has the new value.
template <class T>
class ValueChangeCommand final : public IEditCommand
{
public:
    // before: what target had. byteSize: an estimate of before.
    ValueChangeCommand(T& target, T before, std::size_t byteSize)
        : m_target(target)
        , m_other(std::move(before))
        , m_byteSize(byteSize)
    {
    }

    void Undo() override { std::swap(m_target, m_other); }
    void Redo() override { std::swap(m_target, m_other); }
    std::size_t GetByteSize() const noexcept override { return sizeof(*this) + m_byteSize; }

private:
    T& m_target;
    T m_other; // The value that target does not have now.
    std::size_t m_byteSize;
};

} // namespace reality::editor
