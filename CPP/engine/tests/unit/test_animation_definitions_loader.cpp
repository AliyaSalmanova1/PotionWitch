/**
 * Unit tests for animation_definitions parsing in the GameData loader.
 *
 * Verifies that animation_definitions are correctly parsed from JSON into
 * Blackboard keys, and that missing animation_definitions are handled gracefully.
 *
 * Testing Framework: Catch2
 * Requirements tested: 5.1, 5.2, 13.1, 13.2
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"
#include "engine/gamedata_loader.hpp"
#include <fstream>
#include <cstdio>

TEST_CASE("AnimationDefinitionsLoader: ParsesAnimationDefinitions",
          "[gamedata_loader][animation_definitions]") {
    // Create a temporary JSON file with animation_definitions
    std::string tmp_path = "test_anim_defs_parse.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "title": "Test", "width": 800, "height": 600 },
            "animation_definitions": {
                "gem_red": {
                    "idle": {
                        "start_frame": 0,
                        "frame_count": 1,
                        "frame_duration": 0.0,
                        "looping": false
                    },
                    "highlighted": {
                        "start_frame": 1,
                        "frame_count": 2,
                        "frame_duration": 0.3,
                        "looping": true
                    }
                }
            }
        })";
    }

    EntityManager em;
    ComponentStorage cs;
    Blackboard bb;

    load_game_data(tmp_path, em, cs, bb);

    // Verify idle definition
    REQUIRE(bb.has("anim_def.gem_red.idle.start_frame"));
    REQUIRE(bb.get<int>("anim_def.gem_red.idle.start_frame") == 0);
    REQUIRE(bb.get<int>("anim_def.gem_red.idle.frame_count") == 1);
    REQUIRE_THAT(bb.get<float>("anim_def.gem_red.idle.frame_duration"),
                 Catch::Matchers::WithinAbs(0.0f, 0.001f));
    REQUIRE(bb.get<bool>("anim_def.gem_red.idle.looping") == false);

    // Verify highlighted definition
    REQUIRE(bb.has("anim_def.gem_red.highlighted.start_frame"));
    REQUIRE(bb.get<int>("anim_def.gem_red.highlighted.start_frame") == 1);
    REQUIRE(bb.get<int>("anim_def.gem_red.highlighted.frame_count") == 2);
    REQUIRE_THAT(bb.get<float>("anim_def.gem_red.highlighted.frame_duration"),
                 Catch::Matchers::WithinAbs(0.3f, 0.001f));
    REQUIRE(bb.get<bool>("anim_def.gem_red.highlighted.looping") == true);

    std::remove(tmp_path.c_str());
}

TEST_CASE("AnimationDefinitionsLoader: ParsesInitialAnimationStates",
          "[gamedata_loader][animation_definitions]") {
    // initial_animation_states maps gem color -> the state a gem starts in.
    std::string tmp_path = "test_initial_anim_states.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "title": "Test", "width": 800, "height": 600 },
            "initial_animation_states": {
                "gem_red": "pulse",
                "gem_blue": "rotating"
            }
        })";
    }

    EntityManager em;
    ComponentStorage cs;
    Blackboard bb;

    load_game_data(tmp_path, em, cs, bb);

    REQUIRE(bb.has("anim_def.gem_red.initial_state"));
    REQUIRE(bb.get<std::string>("anim_def.gem_red.initial_state") == "pulse");
    REQUIRE(bb.get<std::string>("anim_def.gem_blue.initial_state") == "rotating");
    // A color with no entry stays absent — BlockSpawnSystem defaults it to "rotating".
    REQUIRE_FALSE(bb.has("anim_def.gem_green.initial_state"));

    std::remove(tmp_path.c_str());
}

TEST_CASE("AnimationDefinitionsLoader: MissingAnimationDefinitions",
          "[gamedata_loader][animation_definitions]") {
    // Create a temporary JSON file WITHOUT animation_definitions
    std::string tmp_path = "test_anim_defs_missing.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "title": "Test", "width": 800, "height": 600 }
        })";
    }

    EntityManager em;
    ComponentStorage cs;
    Blackboard bb;

    // Should not throw
    REQUIRE_NOTHROW(load_game_data(tmp_path, em, cs, bb));

    // No animation definition keys should be present
    REQUIRE_FALSE(bb.has("anim_def.gem_red.idle.start_frame"));

    std::remove(tmp_path.c_str());
}
