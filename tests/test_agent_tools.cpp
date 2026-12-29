#include "agent/tools/things.h"
#include "core/placing.h"
#include "core/text.h"
#include "tests/agent_helpers.h"

using namespace boron;
using namespace boron::core;
using boron::agent::NameOf;
using boron::tests::PlainProject;

namespace {

// A robot with a body and a leg on it, a ball beside it and a goal.
struct Scene : PlainProject {
    std::string body = tests::AddPart(p), leg = tests::AddPart(p, body), ball = AddObstacle(p, ProxyShape::Sphere, {3, 0, 0}), goal = AddTrigger(p, TriggerKind::GoalZone, {5, 0, 1});
    Scene() {
        RenameEntity(p, body, "Body");
        RenameEntity(p, leg, "Left Leg");
        RenameEntity(p, ball, "Ball");
        RenameEntity(p, goal, "Goal");
    }
    bool Has(std::string_view text, std::string_view part) const { return text.find(part) != std::string_view::npos; }
};

}  // namespace

TEST_CASE("The scene can be listed and read") {
    Scene s;
    s.Do("scene.add", {{"kind", "hinge"}, {"on", "left leg"}, {"name", "Knee"}});
    s.locked = {s.ball};
    const std::string all = s.Read("scene.list");
    CHECK(s.Has(all, "- **Ball** 3D Object, locked"));
    CHECK(s.Has(all, "- **Goal** Goal Zone"));
    CHECK(s.Has(all, "- **Body** Part\n  - **Left Leg** Part\n    - **Knee** Hinge"));
    const std::string leg = s.Read("scene.read", {{"item", "Left Leg"}});
    CHECK(s.Has(leg, "Inside: Body"));
    CHECK(s.Has(leg, "Items: Knee"));
    CHECK(s.Has(s.Read("scene.read", {{"item", "Knee"}}), "Point Along: "));
    CHECK(s.Has(s.Read("scene.read", {{"item", "robot"}}), "Items: Body"));
    CHECK(s.Refuse("scene.read", {{"item", "Wing"}}) == "There is nothing called Wing. `scene.list` shows everything.");

    RenameEntity(s.p, s.goal, "Ball");
    CHECK(s.Has(s.Refuse("scene.read", {{"item", "Ball"}}), "2 things are called Ball"));
    CHECK(s.Has(s.Read("scene.list"), "id `" + s.goal + "`"));
    CHECK(s.Has(s.Read("scene.read", {{"item", s.goal}}), "Goal Zone"));
}

TEST_CASE("Every kind of thing can be added") {
    PlainProject s;
    CHECK(s.Refuse("scene.add", {{"kind", "hinge"}}) != "");
    s.Do("scene.add", {{"kind", "robot"}});
    CHECK(s.p.has_robot);
    CHECK(s.Refuse("scene.add", {{"kind", "robot"}}) == Word("content.blocked.robot"));
    CHECK(s.Refuse("scene.add", {{"kind", "hinge"}, {"on", "robot"}}) != "");  // it holds no part yet
    s.Do("scene.add", {{"kind", "box"}, {"on", "robot"}, {"name", "Body"}});
    REQUIRE(s.p.parts.size() == 1);
    s.Do("scene.add", {{"kind", "container"}, {"name", "Group"}});
    s.Do("scene.add", {{"kind", "sphere"}, {"on", "Group"}, {"name", "Ball"}, {"position", {1, 2, 3}}});
    CHECK(s.p.obstacles.at(0).parent_id == s.p.containers.at(0).id);
    CHECK(s.p.obstacles[0].transform.pos == Vec3{1, 2, 3});
    s.Do("scene.add", {{"kind", "Goal Zone"}});
    CHECK(s.p.triggers.at(0).kind == TriggerKind::GoalZone);
    CHECK(s.Refuse("scene.add", {{"kind", "goal zone"}, {"on", "Body"}}) != "");
    for (const char* kind : {"thruster", "hinge", "piston"}) s.Do("scene.add", {{"kind", kind}, {"on", "Body"}});
    for (const char* kind : {"ray fan", "sonar", "radar", "altimeter", "depth_grid", "object tracker"}) s.Do("scene.add", {{"kind", kind}, {"on", "Body"}});
    CHECK(s.p.engines.size() == 3);
    CHECK(s.p.sensors.size() == 6);
    CHECK(s.p.engines[2].kind == EngineKind::Piston);
}

TEST_CASE("Things can be moved, placed and turned") {
    Scene s;
    const Vec3 before = EntityFrame(s.p, s.ball)->pos;
    s.Do("scene.move", {{"item", "Ball"}, {"to", "Body"}});
    CHECK(s.p.parts.size() == 3);
    CHECK(Length(EntityFrame(s.p, s.ball)->pos - before) < 1e-4f);  // still there
    CHECK(s.Has(s.Read("scene.move", {{"item", "Ball"}, {"to", "Body"}}), "already"));
    CHECK(s.Refuse("scene.move", {{"item", "Body"}, {"to", "Left Leg"}}) == "Body cannot go on Left Leg.");
    CHECK(s.Refuse("scene.move", {{"item", "Goal"}, {"to", "Body"}}) != "");
    s.Do("scene.move", {{"item", "Ball"}, {"to", "environment"}});
    CHECK(s.p.obstacles.size() == 1);

    s.Do("scene.add", {{"kind", "thruster"}, {"on", "Left Leg"}, {"name", "Jet"}});
    CHECK(s.Has(s.Refuse("scene.move", {{"item", "Left Leg"}, {"to", "environment"}}), "Jet"));  // it would be lost
    s.Do("scene.place", {{"item", "Jet"}, {"along", "down"}, {"position", "0, 0, -1"}});
    CHECK(DirectionOf(s.p, s.p.engines[0].id) == Direction::Down);
    CHECK(s.p.engines[0].pos == Vec3{0, 0, -1});
    s.Do("scene.place", {{"item", "Jet"}, {"turn", 90}, {"tilt", 0}});
    CHECK(DirectionOf(s.p, s.p.engines[0].id) == Direction::Left);
    s.Do("scene.place", {{"item", "Left Leg"}, {"rotation", {0, 45, 0}}});
    CHECK(FindPart(s.p, s.leg)->transform.rot_deg == Vec3{0, 45, 0});
    CHECK(s.Refuse("scene.place", {{"item", "Jet"}, {"rotation", {0, 45, 0}}}) != "");
    CHECK(s.Refuse("scene.place", {{"item", "Body"}, {"along", "up"}}) != "");
    CHECK(s.Refuse("scene.place", {{"item", "Goal"}, {"rotation", {0, 45, 0}}}) == "Goal cannot be turned.");
    CHECK(s.Refuse("scene.place", {{"item", "Jet"}, {"tilt", 91}}) != "");
    CHECK(s.Refuse("scene.place", {{"item", "Jet"}, {"tilt", 1}, {"along", "up"}}) != "");
    CHECK(s.Refuse("scene.place", {{"item", "Jet"}}) != "");
}

TEST_CASE("Things can be removed, renamed, copied and mirrored") {
    Scene s;
    s.Do("scene.place", {{"item", "Left Leg"}, {"position", {0, 0.5, 0}}});
    s.Do("scene.mirror", {{"item", "Left Leg"}});
    REQUIRE(s.p.parts.size() == 3);
    const std::string twin = PartnerOf(s.p, s.leg);
    CHECK(FindPart(s.p, twin)->transform.pos[1] == doctest::Approx(-0.5f));
    s.Do("scene.place", {{"item", "Left Leg"}, {"position", {0, 0.8, 0}}});
    CHECK(FindPart(s.p, twin)->transform.pos[1] == doctest::Approx(-0.8f));  // the other side follows
    s.Do("settings.set", {{"item", "Left Leg"}, {"name", "Mass"}, {"value", 7}});
    CHECK(FindPart(s.p, twin)->mass == 7);
    CHECK(s.Refuse("scene.mirror", {{"item", "Left Leg"}}) != "");
    CHECK(s.Refuse("scene.mirror", {{"item", "Ball"}}) != "");

    s.Do("scene.rename", {{"item", "Ball"}, {"name", " Red Ball "}});
    CHECK(s.p.obstacles[0].name == "Red Ball");
    CHECK(s.Refuse("scene.rename", {{"item", "Goal"}, {"name", "Body"}}) == "Something else is already called Body.");
    CHECK(s.Refuse("scene.rename", {{"item", "Goal"}, {"name", " "}}) != "");
    s.Do("scene.rename", {{"item", "Goal"}, {"name", "goal"}});
    s.Do("scene.duplicate", {{"item", "Red Ball"}});
    CHECK(s.p.obstacles.size() == 2);
    CHECK(s.Refuse("scene.duplicate", {{"item", "robot"}}) != "");
    CHECK(s.Run("scene.remove", {{"item", "Body"}}).change == "Removed Body and 2 things on it");
    CHECK(s.p.parts.empty());
}

TEST_CASE("What is locked stays as it is") {
    Scene s;
    s.Do("scene.mirror", {{"item", "Left Leg"}});
    s.locked = {s.leg};
    const std::string twin = NameOf(s.p, PartnerOf(s.p, s.leg));
    CHECK(s.Refuse("settings.set", {{"item", "Left Leg"}, {"name", "Mass"}, {"value", 7}}) == "Left Leg is locked. Only the user can unlock it, in the Hierarchy.");
    CHECK(s.Refuse("settings.set", {{"item", twin}, {"name", "Mass"}, {"value", 7}}) != "");  // the leg would follow
    CHECK(s.Refuse("scene.remove", {{"item", "Body"}}) != "");  // the leg is on it
    CHECK(s.Refuse("scene.move", {{"item", "Ball"}, {"to", "Left Leg"}}) != "");
    CHECK(s.Refuse("scene.add", {{"kind", "hinge"}, {"on", "Left Leg"}}) != "");
    for (const char* tool : {"scene.rename", "scene.place", "scene.remove"}) {
        nlohmann::json in = {{"item", "Left Leg"}};
        if (tool == std::string("scene.rename")) in["name"] = "X";
        if (tool == std::string("scene.place")) in["position"] = {1, 1, 1};
        CHECK(s.Refuse(tool, in) != "");
    }
    s.Do("settings.set", {{"item", "Body"}, {"name", "Mass"}, {"value", 7}});
}

TEST_CASE("Settings can be listed and set, within the limits of the Inspector") {
    Scene s;
    s.Do("scene.add", {{"kind", "thruster"}, {"on", "Body"}, {"name", "Main_Engine"}});
    CHECK(s.Has(s.Read("settings.list", {{"item", "main engine"}}), "- **Max Force** 20 N (0.001 to 100000 N)"));
    CHECK(s.Run("settings.set", {{"item", "Main_Engine"}, {"name", "max_force"}, {"value", "500 N"}}).change == "Set Max Force of Main_Engine from 20 N to 500 N");
    CHECK(s.p.engines[0].max_force == 500);
    CHECK(s.Read("settings.set", {{"item", "Main_Engine"}, {"name", "Max Force"}, {"value", 500}}) == "Max Force of Main_Engine already is 500 N.");
    CHECK(s.Refuse("settings.set", {{"item", "Main_Engine"}, {"name", "Max Force"}, {"value", -5}}) == "Max Force can be set to: 0.001 to 100000 N.");
    CHECK(s.Has(s.Refuse("settings.set", {{"item", "Main_Engine"}, {"name", "Color"}, {"value", 1}}), "It has: Kind, Max Force"));
    CHECK(s.Run("settings.set", {{"item", "project"}, {"name", "Crash Pen"}, {"value", 20}}).change == "Set Crash Pen from 35 to 20");
    s.Do("settings.set", {{"item", "environment"}, {"name", "wind"}, {"value", {1, 0, 0}}});
    CHECK(s.p.sim.base_wind == Vec3{1, 0, 0});
    s.Do("settings.set", {{"item", "robot"}, {"name", "Fixed in Place"}, {"value", true}});
    CHECK(s.p.robot_fixed);
    s.Do("scene.add", {{"kind", "container"}, {"name", "Group"}});
    CHECK(s.Read("settings.list", {{"item", "Group"}}) == "Group has no settings.");
}
