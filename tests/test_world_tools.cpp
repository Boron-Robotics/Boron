#include "core/placing.h"
#include "core/surroundings.h"
#include "tests/agent_helpers.h"

using namespace boron;
using namespace boron::core;
using boron::tests::PlainProject;

namespace {

// A box of 0.5 m on flat ground at 1 m, with a leg below it, and a ball 3 m ahead.
struct World : PlainProject {
    std::string body = tests::AddPart(p), leg = tests::AddPart(p, body), ball = AddObstacle(p, ProxyShape::Sphere, {3, 0, 0});
    World() {
        RenameEntity(p, body, "Body");
        RenameEntity(p, leg, "Leg");
        RenameEntity(p, ball, "Ball");
        p.terrain_heights.assign(size_t{p.terrain_width} * p.terrain_height, 0.0f);
        p.robot_pose.pos = {0, 0, 1};
        p.parts[0].half_extents = {0.25f, 0.25f, 0.25f};
        p.parts[1].half_extents = {0.05f, 0.05f, 0.25f};
        p.parts[1].transform.pos = {0, 0, -0.5f};
        p.obstacles[0].half_extents = {0.5f, 0.5f, 0.5f};
        p.obstacles[0].transform.pos = {3, 0, 1};
        p.obstacles[0].mass = 0;
    }
    static bool Has(std::string_view text, std::string_view part) { return text.find(part) != std::string_view::npos; }
};

}  // namespace

TEST_CASE("The surroundings are the scene as it is built") {
    World w;
    AddTrigger(w.p, TriggerKind::SpawnPoint, {50, 0, 9});  // where it starts does not matter
    AddTrigger(w.p, TriggerKind::GoalZone, {1.5f, 0, 1});  // nothing to see
    std::string err;
    const auto world = Surroundings::Create(w.p, err);
    REQUIRE_MESSAGE(world, err);
    const auto ahead = world->Look({0, 0, 1}, {1, 0, 0}, 100, {w.body});
    REQUIRE(ahead);
    CHECK(ahead->id == w.ball);
    CHECK(ahead->distance == doctest::Approx(2.5).epsilon(0.001));
    CHECK_FALSE(world->Look({0, 0, 1}, {1, 0, 0}, 2, {w.body}));
    CHECK(world->Look({0, 0, 1}, {1, 0, 0}, 100)->id == w.body);
    const auto down = world->Look({9, 0, 4}, {0, 0, -1}, 100);
    REQUIRE(down);
    CHECK(down->id.empty());
    CHECK(down->distance == doctest::Approx(4).epsilon(0.001));
    CHECK(*world->Gap(w.body, w.ball, 100) == doctest::Approx(2.25).epsilon(0.01));
    CHECK_FALSE(world->Gap(w.body, w.ball, 1));
    CHECK_FALSE(world->Gap(w.body, "nobody", 100));
    w.p.obstacles[0].hidden = true;
    CHECK_FALSE(Surroundings::Create(w.p, err)->Look({0, 0, 1}, {1, 0, 0}, 100, {w.body}));
}

TEST_CASE("world.measure gives places that scene.add understands") {
    World w;
    w.p.parts[0].transform.rot_deg = {0, 0, 90};  // its front faces left now
    const std::string body = w.Read("world.measure", {{"item", "Body"}});
    CHECK(w.Has(body, "- 0.25, 0, 0 faces Left"));
    CHECK(w.Has(body, "- 0, 0, 0.25 faces Up"));
    CHECK(w.Has(body, "Size: 0.5, 0.5, 0.5 m"));
    w.Do("scene.add", {{"kind", "thruster"}, {"on", "Body"}, {"name", "Push"}, {"position", {0.25, 0, 0}}});
    w.Do("scene.place", {{"item", "Push"}, {"along", "Left"}});
    CHECK(w.Has(w.Read("world.measure", {{"item", "Body"}}), "**Push** Thruster, at 0.25, 0, 0, points Left"));
    CHECK(w.Has(w.Read("world.measure", {{"item", "Push"}}), "Middle in the world: 0, 0.25, 1 m"));
    CHECK_FALSE(w.Has(w.Read("world.measure", {{"item", "Leg"}}), "Push"));
    CHECK(w.Has(w.Read("world.measure", {{"item", "Robot"}}), "Center of mass in the world: 0, 0, 0.955 m"));
    const std::string way = w.Read("world.measure", {{"item", "Body"}, {"to", "Ball"}});
    CHECK(w.Has(way, "it is 3 m"));
    CHECK(w.Has(way, "there are 2.2"));
    CHECK(w.Has(w.Refuse("world.measure", {{"item", "Nobody"}}), "Nobody"));
}

TEST_CASE("The ground, what is in sight and what is near can be asked for") {
    World w;
    const std::string ground = w.Read("world.ground", {{"x", 1}, {"y", 2}});
    CHECK(w.Has(ground, "height of 0 m"));
    w.Refuse("world.ground", {{"x", 100000}, {"y", 0}});

    const std::string around = w.Read("world.look", {{"item", "robot"}});
    CHECK(w.Has(around, "- Forward: Ball, in 2.567 m"));
    CHECK(w.Has(around, "- Up: nothing"));
    CHECK(w.Has(around, "- Down: The ground, in "));
    CHECK_FALSE(w.Has(w.Read("world.look", {{"item", "robot"}, {"along", "Up"}}), "Ball"));
    CHECK(w.Has(w.Read("world.look", {{"position", {3, 0, 5}}, {"along", "Down"}}), "Ball, in 3.5 m"));
    w.Refuse("world.look");
    w.Refuse("world.look", {{"item", "robot"}, {"position", {0, 0, 0}}});

    w.Do("scene.add", {{"kind", "sonar"}, {"on", "Body"}, {"name", "Eye"}});
    CHECK(w.Has(w.Read("world.look", {{"item", "Eye"}}), "Ball, at 2."));
    w.p.sensors[0].geomgroup_mask = 0;
    CHECK(w.Has(w.Read("world.look", {{"item", "Eye"}}), "sees nothing"));

    AddTrigger(w.p, TriggerKind::GoalZone, {1, 0, 1});
    const std::string near = w.Read("world.near", {{"item", "robot"}});
    CHECK(near.find("Goal") < near.find("**Ball**"));
    CHECK_FALSE(w.Has(near, "Leg"));
    CHECK(w.Has(w.Read("world.near", {{"item", "Leg"}}), "**Ball**"));
    CHECK_FALSE(w.Has(w.Read("world.near", {{"position", {0, 0, 1}}, {"within", 0.5}}), "Ball"));
}

TEST_CASE("world.check finds what does not stand right") {
    World w;
    w.p.obstacles[0].transform.pos = {3, 0, 0.5f};
    CHECK(w.Has(w.Read("world.check"), "Nothing floats"));
    w.p.obstacles[0].transform.pos[2] = 2;
    CHECK(w.Has(w.Read("world.check"), "Ball floats 1.5 m"));
    w.p.obstacles[0].mass = 1;
    CHECK(w.Has(w.Read("world.check"), "Ball can move and falls 1.5 m"));
    w.p.obstacles[0].transform.pos[2] = 0.3f;
    CHECK(w.Has(w.Read("world.check"), "Ball can move and is 0.2 m in the ground"));
    w.p.obstacles[0].transform.pos[2] = -5;
    CHECK(w.Has(w.Read("world.check"), "completely below"));
    w.p.obstacles[0].transform.pos = {0.6f, 0, 1};
    CHECK(w.Has(w.Read("world.check"), "in Body"));
    const std::string spawn = AddTrigger(w.p, TriggerKind::SpawnPoint, {-9, 0, 3});  // the robot is not there then
    CHECK_FALSE(w.Has(w.Read("world.check"), "in Body"));
    RemoveEntity(w.p, spawn);
    w.p.obstacles[0].transform.pos = {3, 0, 0.5f};
    w.p.parts[1].transform.pos = {0, 0, -0.7f};
    CHECK(w.Has(w.Read("world.check"), "Leg is not close to another part of the robot. The nearest is 0.2 m away"));
    AddTrigger(w.p, TriggerKind::GoalZone, {1, 0, -1});
    CHECK(w.Has(w.Read("world.check"), "1 m below the ground"));
}

TEST_CASE("What the user has selected is known") {
    World w;
    CHECK(w.Has(w.Read("scene.selected"), "Nothing"));
    w.selected = {w.leg, "gone"};
    CHECK(w.Has(w.Read("scene.selected"), "**Leg** Part, id `" + w.leg + "`"));
}
