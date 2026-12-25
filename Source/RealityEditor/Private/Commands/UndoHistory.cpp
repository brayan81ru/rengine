#include <RealityEditor/Commands/UndoHistory.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Selection/Selection.h>

#include <algorithm>
#include <ranges>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<std::int32_t> CVarMaxMemory("sys.Editor.Undo.MaxMemory", 256,
                                       "MiB of the steps of undo of a document. The oldest are forgotten.",
                                       core::CVarFlags::None, {.m_min = 0.0, .m_unit = "MiB"});

} // namespace

void UndoHistory::Begin(std::string label)
{
    REALITY_ASSERT(!m_open);
    Step step;
    step.label = std::move(label);
    if (m_selection != nullptr)
    {
        step.before = m_selection->GetState();
    }
    m_open = std::move(step);
}

void UndoHistory::Add(std::unique_ptr<IEditCommand> command)
{
    REALITY_ASSERT(m_open);
    if (m_open && command)
    {
        m_open->commands.push_back(std::move(command));
    }
}

void UndoHistory::Commit()
{
    REALITY_ASSERT(m_open);
    if (!m_open || m_open->commands.empty())
    {
        m_open.reset();
        return;
    }
    if (m_selection != nullptr)
    {
        m_open->after = m_selection->GetState();
    }
    m_open->stateId = ++m_lastState;
    m_steps.erase(m_steps.begin() + static_cast<std::ptrdiff_t>(m_position), m_steps.end());
    m_steps.push_back(std::move(*m_open));
    m_open.reset();
    m_position = m_steps.size();

    const std::size_t limit = static_cast<std::size_t>(std::max(CVarMaxMemory.Get(), 0)) * 1024 * 1024;
    for (std::size_t size = GetByteSize(); m_steps.size() > 1 && size > limit; size = GetByteSize())
    {
        m_baseState = m_steps.front().stateId;
        m_steps.pop_front();
        --m_position;
    }
}

void UndoHistory::Cancel()
{
    REALITY_ASSERT(m_open);
    if (!m_open)
    {
        return;
    }
    for (const auto& command : std::views::reverse(m_open->commands))
    {
        command->Undo();
    }
    if (m_selection != nullptr)
    {
        m_selection->SetState(m_open->before);
    }
    m_open.reset();
}

void UndoHistory::Push(std::string label, std::unique_ptr<IEditCommand> command)
{
    Begin(std::move(label));
    Add(std::move(command));
    Commit();
}

bool UndoHistory::Undo()
{
    if (!CanUndo())
    {
        return false;
    }
    const Step& step = m_steps[--m_position];
    for (const auto& command : std::views::reverse(step.commands))
    {
        command->Undo();
    }
    if (m_selection != nullptr)
    {
        m_selection->SetState(step.before);
    }
    return true;
}

bool UndoHistory::Redo()
{
    if (!CanRedo())
    {
        return false;
    }
    const Step& step = m_steps[m_position++];
    for (const auto& command : step.commands)
    {
        command->Redo();
    }
    if (m_selection != nullptr)
    {
        m_selection->SetState(step.after);
    }
    return true;
}

std::string_view UndoHistory::GetUndoLabel() const noexcept
{
    return CanUndo() ? std::string_view(m_steps[m_position - 1].label) : std::string_view();
}

std::string_view UndoHistory::GetRedoLabel() const noexcept
{
    return CanRedo() ? std::string_view(m_steps[m_position].label) : std::string_view();
}

void UndoHistory::Clear()
{
    m_steps.clear();
    m_open.reset();
    m_position = 0;
    m_baseState = ++m_lastState;
    m_savedState = m_baseState;
}

std::uint64_t UndoHistory::GetStateId() const noexcept
{
    return m_position == 0 ? m_baseState : m_steps[m_position - 1].stateId;
}

std::size_t UndoHistory::GetByteSize() const noexcept
{
    std::size_t size = 0;
    for (const Step& step : m_steps)
    {
        size += sizeof(Step) + step.label.size()
            + (step.before.m_entities.size() + step.after.m_entities.size()) * sizeof(engine::SceneEntityId);
        for (const auto& command : step.commands)
        {
            size += command->GetByteSize();
        }
    }
    return size;
}

} // namespace reality::editor
