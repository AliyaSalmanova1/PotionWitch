/**
 * Unit tests for BlockPhysicsSystem and GameData loader physics parsing.
 *
 * These tests verify that the BlockPhysicsSystem correctly:
 * - Detects gaps in columns and assigns Falling components
 * - Animates falling blocks by decrementing visual_row
 * - Clamps and lands blocks at their target row
 * - Handles edge cases (no gaps, empty columns, already falling)
 *
 * Also verifies the GameData loader correctly parses the physics section.
 *
 * Requirements tested: 15.1, 15.2, 15.3, 15.4, 15.5, 16.1, 16.2, 16.3,
 *                      4.1, 4.2, 4.3, 18.1, 18.2, 2.4
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "engine/gamedata_loader.hpp"
#include "game/block_physics_system.hpp"
#include <fstream>
#include <cstdio>
#include <string>

/// Helper: set up Blackboard with standard 8x8 grid and physics config
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<float>("physics.fall_speed", 8.0f);
    bb.set<double>("delta_time", 0.016);
}

/// Helper: create a block entity at (col, row) with a given gem_color
static Entity create_block(EntityManager& em, ComponentStorage& storage,
                           int col, int row, const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{col, row, static_cast<float>(row)});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

// -----------------------------------------------------------------------
// 6.1 SingleGap_FallingAssigned
// Column 0 has rows 0, 1, 3 (gap at row 2) → entity at row 3 gets
// Falling{target=2}
// Validates: Requirement 15.1
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: SingleGap_FallingAssigned", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 0, 1, "blue");
    Entity e3 = create_block(em, storage, 0, 3, "green");

    BlockPhysicsSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<Falling>(e0));
    CHECK_FALSE(storage.has_component<Falling>(e1));
    REQUIRE(storage.has_component<Falling>(e3));
    auto fall = storage.get_component<Falling>(e3);
    CHECK(fall->get().target_row == 2);
}

// -----------------------------------------------------------------------
// 6.2 MultipleGaps_FallingAssigned
// Column 0 has rows 0, 3, 5 (gaps at 1, 2, 4) → entity at row 3 gets
// Falling{target=1}, entity at row 5 gets Falling{target=2}
// Validates: Requirement 15.2
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: MultipleGaps_FallingAssigned", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e3 = create_block(em, storage, 0, 3, "blue");
    Entity e5 = create_block(em, storage, 0, 5, "green");

    BlockPhysicsSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<Falling>(e0));

    REQUIRE(storage.has_component<Falling>(e3));
    auto fall3 = storage.get_component<Falling>(e3);
    CHECK(fall3->get().target_row == 1);

    REQUIRE(storage.has_component<Falling>(e5));
    auto fall5 = storage.get_component<Falling>(e5);
    CHECK(fall5->get().target_row == 2);
}

// -----------------------------------------------------------------------
// 6.3 NoGaps_NoFalling
// Column 0 has rows 0, 1, 2, 3 (contiguous) → no Falling
// Validates: Requirement 15.3
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: NoGaps_NoFalling", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 0, 1, "blue");
    Entity e2 = create_block(em, storage, 0, 2, "green");
    Entity e3 = create_block(em, storage, 0, 3, "yellow");

    BlockPhysicsSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<Falling>(e0));
    CHECK_FALSE(storage.has_component<Falling>(e1));
    CHECK_FALSE(storage.has_component<Falling>(e2));
    CHECK_FALSE(storage.has_component<Falling>(e3));
}

// -----------------------------------------------------------------------
// 6.4 EmptyColumn_NoFalling
// No blocks in column 0 → no Falling
// Validates: Requirement 15.4
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: EmptyColumn_NoFalling", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // No blocks created

    BlockPhysicsSystem system;
    system.update(storage, bb);

    auto falling = storage.entities_with_component<Falling>();
    CHECK(falling.empty());
}

// -----------------------------------------------------------------------
// 6.5 AlreadyFalling_NoSecondFalling
// Entity with existing Falling excluded from grid lookup, not modified
// Validates: Requirement 15.5, 2.4
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: AlreadyFalling_NoSecondFalling", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e5 = create_block(em, storage, 0, 5, "blue");
    storage.add_component<Falling>(e5, Falling{2, 8.0f});

    BlockPhysicsSystem system;
    system.update(storage, bb);

    // The already-falling entity should still have its original Falling
    REQUIRE(storage.has_component<Falling>(e5));
    auto fall = storage.get_component<Falling>(e5);
    CHECK(fall->get().target_row == 2);

    // The settled entity at row 0 should NOT have Falling (no gap below it)
    CHECK_FALSE(storage.has_component<Falling>(e0));
}

// -----------------------------------------------------------------------
// 6.6 FallingAnimation_VisualRowDecrement
// visual_row=4.0, speed=8.0, dt=0.1 → visual_row ≈ 3.2, still Falling
// Validates: Requirement 16.1
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: FallingAnimation_VisualRowDecrement", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<float>("physics.fall_speed", 8.0f);
    bb.set<double>("delta_time", 0.1);

    Entity e = create_block(em, storage, 0, 4, "red");
    storage.add_component<Falling>(e, Falling{2, 8.0f});

    BlockPhysicsSystem system;
    system.update(storage, bb);

    auto gp = storage.get_component<GridPosition>(e);
    REQUIRE(gp.has_value());
    CHECK_THAT(gp->get().visual_row,
               Catch::Matchers::WithinAbs(3.2f, 0.01f));

    // Still falling — not landed yet
    CHECK(storage.has_component<Falling>(e));

    // GridPosition.row should NOT be updated until landing
    CHECK(gp->get().row == 4);
}

// -----------------------------------------------------------------------
// 6.7 FallingAnimation_ClampAndLand
// visual_row=2.05, speed=8.0, dt=0.1 → clamp to 2.0, row=2, Falling removed
// Validates: Requirement 16.2, 16.3
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: FallingAnimation_ClampAndLand", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<float>("physics.fall_speed", 8.0f);
    bb.set<double>("delta_time", 0.1);

    // Fill rows 0 and 1 so gap detection doesn't re-add Falling after landing
    Entity filler0 = em.create_entity();
    storage.add_component<GridPosition>(filler0, GridPosition{0, 0, 0.0f});
    storage.add_component<BlockType>(filler0, BlockType{"blue", 0, false});
    Entity filler1 = em.create_entity();
    storage.add_component<GridPosition>(filler1, GridPosition{0, 1, 1.0f});
    storage.add_component<BlockType>(filler1, BlockType{"blue", 0, false});

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{0, 4, 2.05f});
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});
    storage.add_component<Falling>(e, Falling{2, 8.0f});

    BlockPhysicsSystem system;
    system.update(storage, bb);

    auto gp = storage.get_component<GridPosition>(e);
    REQUIRE(gp.has_value());
    CHECK(gp->get().visual_row == 2.0f);
    CHECK(gp->get().row == 2);
    CHECK_FALSE(storage.has_component<Falling>(e));
}

// -----------------------------------------------------------------------
// 6.8 Landing_RowUpdatedFallingRemoved
// visual_row=3.0, speed=8.0, dt=0.5 → 3.0 - 4.0 = -1.0, clamp to 2.0
// Validates: Requirement 4.1, 4.2, 4.3
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: Landing_RowUpdatedFallingRemoved", "[block_physics]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<float>("physics.fall_speed", 8.0f);
    bb.set<double>("delta_time", 0.5);

    // Fill rows 0 and 1 so gap detection doesn't re-add Falling after landing
    Entity filler0 = em.create_entity();
    storage.add_component<GridPosition>(filler0, GridPosition{0, 0, 0.0f});
    storage.add_component<BlockType>(filler0, BlockType{"blue", 0, false});
    Entity filler1 = em.create_entity();
    storage.add_component<GridPosition>(filler1, GridPosition{0, 1, 1.0f});
    storage.add_component<BlockType>(filler1, BlockType{"blue", 0, false});

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{0, 5, 3.0f});
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});
    storage.add_component<Falling>(e, Falling{2, 8.0f});

    BlockPhysicsSystem system;
    system.update(storage, bb);

    auto gp = storage.get_component<GridPosition>(e);
    REQUIRE(gp.has_value());
    CHECK(gp->get().row == 2);
    CHECK(gp->get().visual_row == 2.0f);
    CHECK_FALSE(storage.has_component<Falling>(e));
}

// -----------------------------------------------------------------------
// 6.9 PhysicsLoaderWithSection
// Temp JSON with physics → Blackboard has physics.fall_speed
// Validates: Requirement 18.1
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: PhysicsLoaderWithSection", "[block_physics]") {
    const std::string tmp_path = "test_physics_with_section.json";

    // Write minimal valid JSON with physics section
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": {"width": 800, "height": 600},
            "physics": {"fall_speed": 8.0}
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    load_game_data(tmp_path, em, storage, bb);

    CHECK(bb.has("physics.fall_speed"));
    CHECK(bb.get<float>("physics.fall_speed") == 8.0f);

    std::remove(tmp_path.c_str());
}

// -----------------------------------------------------------------------
// 6.10 PhysicsLoaderWithoutSection
// Temp JSON without physics → no error, no key
// Validates: Requirement 18.2
// -----------------------------------------------------------------------
TEST_CASE("BlockPhysics: PhysicsLoaderWithoutSection", "[block_physics]") {
    const std::string tmp_path = "test_physics_without_section.json";

    // Write minimal valid JSON without physics section
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": {"width": 800, "height": 600}
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    REQUIRE_NOTHROW(load_game_data(tmp_path, em, storage, bb));
    CHECK_FALSE(bb.has("physics.fall_speed"));

    std::remove(tmp_path.c_str());
}
