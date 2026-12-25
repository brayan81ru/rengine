#include "EditedSceneFixture.h"

#include <RealityEditor/Commands/ComponentCommand.h>
#include <RealityEditor/Commands/EntitiesCommand.h>
#include <RealityEditor/Commands/MoveEntitiesCommand.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEngine/Scene/NameComponent.h>

#include <array>
#include <random>

using namespace reality;
using namespace reality::engine;
using namespace reality::editor;

TEST_CASE_FIXTURE(EditedSceneFixture, "Undo: 1000 random operations are undone to the first scene and done again")
{
    std::vector<SceneEntityId> ids;
    for (int i = 0; i < 6; ++i)
    {
        ids.push_back(Id(scene.Add({.m_position = {static_cast<double>(i), 0.0, 0.0}})));
    }
    SceneEditState state(*this);
    UndoHistory& history = state.GetHistory();
    const std::vector<std::byte> first = scene.Write(scene.Save());

    std::mt19937 random(7);
    const auto any = [&]() -> SceneEntityId {
        std::erase_if(ids, [this](SceneEntityId id) { return scene.ids.Find(id) == kNullEntity; });
        return ids.empty() ? SceneEntityId{} : ids[random() % ids.size()];
    };
    // Deleted entities come back with an undo, but here they stay deleted until the end.
    int done = 0;
    while (done < 1000)
    {
        const std::uint32_t operation = random() % 7;
        const SceneEntityId target = any();
        const SceneEntityId other = any();
        std::unique_ptr<IEditCommand> command;
        if (operation == 0 || target.m_value == 0 || ids.size() < 4)
        {
            const Entity parent = random() % 2 == 0 ? scene.ids.Find(target) : kNullEntity;
            const Entity entity = scene.Add({.m_position = {0.0, static_cast<double>(done), 0.0}}, parent);
            ids.push_back(Id(entity));
            command = EntitiesCommand::Created(*this, {&entity, 1});
        }
        else if (operation == 1 && ids.size() > 8)
        {
            const Entity entity = scene.ids.Find(target);
            command = EntitiesCommand::Delete(*this, {&entity, 1});
        }
        else if (operation == 2)
        {
            TransformResult result = TransformResult::Success;
            const SceneEntityId parent = random() % 3 == 0 ? SceneEntityId{} : other;
            const std::array moved{target, any()};
            command = MoveEntitiesCommand::Move(*this, moved, parent, {}, result);
        }
        else if (operation == 3)
        {
            command = ComponentCommand::Add(*this, {&target, 1}, "LinkComponent");
        }
        else if (operation == 4)
        {
            command = random() % 2 == 0 ? ComponentCommand::Remove(*this, {&target, 1}, "LinkComponent")
                                        : ComponentCommand::Reset(*this, {&target, 1}, "LinkComponent");
        }
        else
        {
            const PropertyHandle value(state.GetSource("LinkComponent"), {PropertyObject::Of(target)},
                                       {"LinkComponent", "Value"});
            PropertyValue written = value.GetSource().ReadDefault(value.GetAddress());
            *written.Get<float>() = static_cast<float>(done);
            const std::uint64_t before = history.GetStateId();
            state.GetSession().SetOnce(value, written);
            done += history.GetStateId() != before ? 1 : 0;
            continue;
        }
        if (command)
        {
            history.Push("Operation", std::move(command));
            ++done;
        }
    }

    const std::vector<std::byte> last = scene.Write(scene.Save());
    CHECK(history.IsModified());
    int undone = 0;
    while (state.Undo())
    {
        ++undone;
    }
    CHECK(undone == 1000);
    CHECK(scene.Write(scene.Save()) == first);
    CHECK_FALSE(history.IsModified());
    while (state.Redo())
    {
    }
    CHECK(scene.Write(scene.Save()) == last);
}
