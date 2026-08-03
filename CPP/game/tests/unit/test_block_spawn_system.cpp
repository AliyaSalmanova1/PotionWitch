/**
 * Unit tests for BlockSpawnSystem
 *
 * These tests verify that initial_spawn creates the correct number of
 * entities with the expected components and valid field values.
 *
 * Requirements tested: 14.1, 14.2, 14.3, 14.4, 14.5
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/block_spawn_system.hpp"
#include "game/animation_state_system.hpp"

#include <algorithm>
#include <vector>
#include <string>

/// Helper: set up Blackboard with standard 8×8 grid and atlas config
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<int>("grid.cell_size", 64);
    bb.set<float>("grid.offset_x", 48.0f);
    bb.set<float>("grid.offset_y", 48.0f);
    bb.set<std::vector<std::string>>("grid.gem_colors",
        {"red", "blue", "green", "yellow", "purple", "orange"});
    bb.set<std::string>("atlas.filename", "gems_atlas.png");
    bb.set<int>("atlas.frame_width", 64);
    bb.set<int>("atlas.frame_height", 64);
    bb.set<int>("atlas.columns", 8);
}

// -----------------------------------------------------------------------
// 1. 64 entities created for 8×8 grid
// Validates: Requirement 14.1
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: creates 64 entities", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    BlockSpawnSystem system;
    system.initial_spawn(em, storage, bb);

    auto entities = storage.entities_with_component<GridPosition>();
    CHECK(entities.size() == 64);
}

// -----------------------------------------------------------------------
// 2. All components present on every entity
// Validates: Requirement 14.2
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: all components present", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    BlockSpawnSystem system;
    system.initial_spawn(em, storage, bb);

    auto entities = storage.entities_with_component<GridPosition>();
    for (Entity e : entities) {
        CHECK(storage.has_component<GridPosition>(e));
        CHECK(storage.has_component<BlockType>(e));
        CHECK(storage.has_component<SpriteSheet>(e));
        CHECK(storage.has_component<Animation>(e));
        CHECK(storage.has_component<AnimationState>(e));
        CHECK(storage.has_component<Position>(e));
        CHECK(storage.has_component<Size>(e));
    }
}

// -----------------------------------------------------------------------
// 2b. Each gem spawns in its color's "idle" state, so the AnimationStateSystem
//     applies that color's animation_definitions entry. After one
//     AnimationStateSystem pass, the gem's Animation matches the
//     anim_def.gem_<color>.idle.* values from the Blackboard.
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: gems are data-driven via AnimationState", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);
    // animation_definitions for every color (an "idle" state each)
    const char* colors[] = {"red", "blue", "green", "yellow", "purple", "orange"};
    for (int i = 0; i < 6; ++i) {
        std::string p = std::string("anim_def.gem_") + colors[i] + ".idle";
        bb.set<int>(p + ".start_frame", i * 8);
        bb.set<int>(p + ".frame_count", 8);
        bb.set<float>(p + ".frame_duration", 0.0f);
        bb.set<bool>(p + ".looping", true);
    }

    BlockSpawnSystem spawn;
    spawn.initial_spawn(em, storage, bb);

    AnimationStateSystem anim_state;
    anim_state.update(storage, bb);

    for (Entity e : storage.entities_with_component<GridPosition>()) {
        REQUIRE(storage.has_component<AnimationState>(e));
        CHECK(storage.get_component<AnimationState>(e)->get().current_state == "idle");

        auto bt = storage.get_component<BlockType>(e);
        auto anim = storage.get_component<Animation>(e);
        REQUIRE(bt.has_value());
        REQUIRE(anim.has_value());
        int expected_start = bt->get().color_index * 8;  // anim_def start_frame
        CHECK(anim->get().start_frame == expected_start);
        CHECK(anim->get().frame_count == 8);
    }
}

// -----------------------------------------------------------------------
// 2c. The start state is data-driven per color: initial_animation_states
//     (loaded as anim_def.gem_<color>.initial_state) chooses which state a
//     gem of that color spawns in. Red starts in a NEW "pulse" state while
//     the other colors keep "idle"; AnimationStateSystem then applies
//     each color's matching definition. The "idle" definition is left
//     intact for red — it is simply not the state red starts in.
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: per-color initial state is data-driven", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    const char* colors[] = {"red", "blue", "green", "yellow", "purple", "orange"};
    for (int i = 0; i < 6; ++i) {
        std::string p = std::string("anim_def.gem_") + colors[i] + ".idle";
        bb.set<int>(p + ".start_frame", i * 8);
        bb.set<int>(p + ".frame_count", 8);
        bb.set<float>(p + ".frame_duration", 0.0f);
        bb.set<bool>(p + ".looping", true);
    }
    // Red starts in a NEW state "pulse" (its "idle" definition stays defined).
    bb.set<std::string>("anim_def.gem_red.initial_state", "pulse");
    bb.set<int>("anim_def.gem_red.pulse.start_frame", 2);
    bb.set<int>("anim_def.gem_red.pulse.frame_count", 3);
    bb.set<float>("anim_def.gem_red.pulse.frame_duration", 0.2f);
    bb.set<bool>("anim_def.gem_red.pulse.looping", false);

    BlockSpawnSystem spawn;
    spawn.initial_spawn(em, storage, bb);

    AnimationStateSystem anim_state;
    anim_state.update(storage, bb);

    for (Entity e : storage.entities_with_component<GridPosition>()) {
        auto bt = storage.get_component<BlockType>(e);
        auto as = storage.get_component<AnimationState>(e);
        auto anim = storage.get_component<Animation>(e);
        REQUIRE(bt.has_value());
        REQUIRE(as.has_value());
        REQUIRE(anim.has_value());

        if (bt->get().gem_color == "red") {
            CHECK(as->get().current_state == "pulse");
            CHECK(anim->get().start_frame == 2);
            CHECK(anim->get().frame_count == 3);
            CHECK(anim->get().looping == false);
        } else {
            CHECK(as->get().current_state == "idle");
            CHECK(anim->get().frame_count == 8);
        }
    }
}

// -----------------------------------------------------------------------
// 3. Grid coordinates in range: col in [0,8), row in [0,8)
// Validates: Requirement 14.3
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: grid coordinates in range", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    BlockSpawnSystem system;
    system.initial_spawn(em, storage, bb);

    auto entities = storage.entities_with_component<GridPosition>();
    for (Entity e : entities) {
        auto gp = storage.get_component<GridPosition>(e);
        REQUIRE(gp.has_value());
        CHECK(gp->get().col >= 0);
        CHECK(gp->get().col < 8);
        CHECK(gp->get().row >= 0);
        CHECK(gp->get().row < 8);
    }
}

// -----------------------------------------------------------------------
// 4. Valid gem colors — every gem_color is in the gem_colors list
// Validates: Requirement 14.4
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: valid gem colors", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    BlockSpawnSystem system;
    system.initial_spawn(em, storage, bb);

    std::vector<std::string> valid_colors = {"red", "blue", "green", "yellow", "purple", "orange"};

    auto entities = storage.entities_with_component<BlockType>();
    for (Entity e : entities) {
        auto bt = storage.get_component<BlockType>(e);
        REQUIRE(bt.has_value());
        bool found = std::find(valid_colors.begin(), valid_colors.end(),
                               bt->get().gem_color) != valid_colors.end();
        CHECK(found);
    }
}

// -----------------------------------------------------------------------
// 5. Size matches cell_size: width == height == 64
// Validates: Requirement 14.5
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnSystem: size matches cell_size", "[block_spawn]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    BlockSpawnSystem system;
    system.initial_spawn(em, storage, bb);

    auto entities = storage.entities_with_component<GridPosition>();
    for (Entity e : entities) {
        auto sz = storage.get_component<Size>(e);
        REQUIRE(sz.has_value());
        CHECK(sz->get().width == 64.0f);
        CHECK(sz->get().height == 64.0f);
    }
}
