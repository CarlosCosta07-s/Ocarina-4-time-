#include "party/PlayerContext.hpp"

#include <cassert>
#include <cmath>

int main() {
    using namespace party;

    LocalSession session;
    assert(session.JoinControllerPort(0) == JoinResult::Joined);
    assert(session.JoinControllerPort(1) == JoinResult::Joined);

    PlayerInputArray inputs{};
    inputs[0].active = true;
    inputs[0].playerId = 0;
    inputs[0].controllerPort = 0;
    inputs[0].look = {0.6F, 0.1F};
    inputs[1].active = true;
    inputs[1].playerId = 1;
    inputs[1].controllerPort = 1;
    inputs[1].look = {-0.4F, -0.1F};

    PlayerContextRegistry registry;
    registry.Sync(session, inputs, 1920, 1080);

    assert(registry.GetActiveCount() == 2);
    assert(registry.GetGlobalActionOwner() == 0);
    assert(registry.CanPerformGlobalAction(0, GlobalAction::Pause));
    assert(!registry.CanPerformGlobalAction(1, GlobalAction::Pause));
    assert(registry.CanPerformGlobalAction(0, GlobalAction::Dialogue));
    assert(!registry.CanPerformGlobalAction(1, GlobalAction::SceneTransition));

    PlayerContext* player0 = registry.Get(0);
    PlayerContext* player1 = registry.Get(1);
    assert(player0 != nullptr && player1 != nullptr);
    assert(player0->viewport.x == 0 && player0->viewport.width == 960);
    assert(player1->viewport.x == 960 && player1->viewport.width == 960);
    assert(player0->controllerPort == 0 && player1->controllerPort == 1);
    const Viewport originalPlayer0Viewport = player0->viewport;
    registry.Sync(session, inputs, 0, 1080);
    assert(registry.GetActiveCount() == 2);
    assert(registry.Get(0)->viewport.x == originalPlayer0Viewport.x);
    assert(registry.Get(0)->viewport.width == originalPlayer0Viewport.width);

    assert(registry.BindActor(0, 0x1000U));
    assert(registry.BindActor(1, 0x2000U));
    assert(!registry.BindActor(1, 0x1000U));
    assert(!registry.BindActor(1, 0U));
    assert(!registry.BindActor(3, 0x3000U));

    player0->player.position = {1.0F, 2.0F, 3.0F};
    player1->player.position = {10.0F, 20.0F, 30.0F};
    player0->camera.yaw = 0.75F;
    player1->camera.yaw = -0.5F;
    registry.Sync(session, inputs, 1920, 1080);
    assert(registry.Get(0)->player.position.x == 1.0F);
    assert(registry.Get(1)->player.position.x == 10.0F);
    assert(std::fabs(registry.Get(0)->camera.yaw - 0.75F) < 0.0001F);
    assert(std::fabs(registry.Get(1)->camera.yaw + 0.5F) < 0.0001F);
    assert(registry.Get(0)->actorToken == 0x1000U);
    assert(registry.Get(1)->actorToken == 0x2000U);

    registry.Get(0)->camera.initialized = false;
    registry.Get(1)->camera.initialized = false;
    registry.UpdateCameras(1.0F / 60.0F);
    assert(registry.Get(0)->camera.initialized && registry.Get(1)->camera.initialized);
    assert(std::fabs(registry.Get(0)->camera.yaw) > 0.001F);
    assert(std::fabs(registry.Get(1)->camera.yaw) > 0.001F);
    assert(std::fabs(registry.Get(0)->camera.yaw - registry.Get(1)->camera.yaw) > 0.001F);

    assert(session.LeaveControllerPort(0));
    registry.Sync(session, inputs, 1920, 1080);
    assert(registry.Get(0) == nullptr);
    assert(registry.Get(1) != nullptr);
    assert(registry.GetActiveCount() == 1);
    assert(registry.GetGlobalActionOwner() == 1);
    assert(registry.CanPerformGlobalAction(1, GlobalAction::SceneTransition));
    assert(registry.Get(1)->viewport.width == 1920);
    assert(registry.Get(1)->viewport.height == 1080);

    assert(registry.UnbindActor(1));
    assert(registry.Get(1)->actorToken == 0U);
    assert(!registry.UnbindActor(1));

    assert(session.LeaveControllerPort(1));
    registry.Sync(session, inputs, 1920, 1080);
    assert(registry.GetActiveCount() == 0);
    assert(!registry.GetGlobalActionOwner().has_value());
    assert(!registry.CanPerformGlobalAction(1, GlobalAction::Pause));

    CameraRig rig;
    rig.focus = {10.0F, 5.0F, -3.0F};
    rig.yaw = 0.0F;
    rig.pitch = 0.0F;
    rig.initialized = true;
    const CameraPose pose = BuildCameraPose(rig, 200.0F);
    assert(std::fabs(pose.position.x - 10.0F) < 0.0001F);
    assert(std::fabs(pose.position.y - 5.0F) < 0.0001F);
    assert(std::fabs(pose.position.z + 203.0F) < 0.0001F);
    assert(pose.target.x == 10.0F && pose.target.y == 5.0F && pose.target.z == -3.0F);

    const CameraPose clamped = BuildCameraPose(rig, 0.0F);
    assert(clamped.distance == 40.0F);
    const CameraPose invalid = BuildCameraPose(rig, std::nanf(""));
    assert(invalid.distance == 260.0F);

    return 0;
}
