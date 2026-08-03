/**
 * Unit tests for BlockSpawnSystem::update (per-frame spawn method).
 *
 * These tests verify that the BlockSpawnSystem update method correctly:
 * - Spawns the right number of entities for empty rows
 * - Assigns all required components to spawned gems
 * - Positions spawned gems above the grid with correct Falling targets
 * - Does nothing when the board is full
 *
 * Requirements tested: 17.1, 17.2, 17.3, 17.4
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/block_spawn_system.hpp"
#include <string>
#include <vector>
#include <unordered_set>

/// Helper: set up Blackboard with ALL config needed by BlockSpawnSystem.update
static void setup_full_blackboard(Blackboard& bb) {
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
    bb.set<float>("physics.fall_speed", 8.0f);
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
// 7.1 SpawnCount_TwoEmpty
// Column 0 has rows 0-5 (6 of 8), other cols full → 2 new entities
// Validates: Requirement 17.1
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnUpdate: SpawnCount_TwoEmpty", "[block_spawn_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_full_blackboard(bb);

    // Column 0: rows 0 through 5 (6 blocks, rows 6 and 7 empty)
    for (int row = 0; row < 6; ++row) {
        create_block(em, storage, 0, row, "red");
    }

    // Fill all other columns completely (cols 1-7, rows 0-7)
    for (int col = 1; col < 8; ++col) {
        for (int row = 0; row < 8; ++row) {
            create_block(em, storage, col, row, "blue");
        }
    }

    size_t count_before = em.active_count();

    BlockSpawnSystem system;
    system.update(em, storage, bb);

    size_t count_after = em.active_count();
    CHECK(count_after - count_before == 2);
}

// -----------------------------------------------------------------------
// 7.2 SpawnComponents_AllPresent
// Spawned gem has GridPosition, BlockType, SpriteSheet, Animation,
// Position, Size, Falling
// Validates: Requirement 17.2
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnUpdate: SpawnComponents_AllPresent", "[block_spawn_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_full_blackboard(bb);

    // Column 0: rows 0 through 6 (7 blocks, row 7 empty)
    for (int row = 0; row < 7; ++row) {
        create_block(em, storage, 0, row, "red");
    }

    // Fill all other columns completely
    for (int col = 1; col < 8; ++col) {
        for (int row = 0; row < 8; ++row) {
            create_block(em, storage, col, row, "blue");
        }
    }

    // Record existing entities
    std::unordered_set<Entity> existing;
    auto gp_before = storage.entities_with_component<GridPosition>();
    for (Entity e : gp_before) {
        existing.insert(e);
    }

    BlockSpawnSystem system;
    system.update(em, storage, bb);

    // Find the newly created entity
    auto gp_after = storage.entities_with_component<GridPosition>();
    Entity new_entity = 0;
    bool found = false;
    for (Entity e : gp_after) {
        if (existing.find(e) == existing.end()) {
            new_entity = e;
            found = true;
            break;
        }
    }

    REQUIRE(found);
    CHECK(storage.has_component<GridPosition>(new_entity));
    CHECK(storage.has_component<BlockType>(new_entity));
    CHECK(storage.has_component<SpriteSheet>(new_entity));
    CHECK(storage.has_component<Animation>(new_entity));
    CHECK(storage.has_component<Position>(new_entity));
    CHECK(storage.has_component<Size>(new_entity));
    CHECK(storage.has_component<Falling>(new_entity));
}

// -----------------------------------------------------------------------
// 7.3 SpawnPosition_VisualRowAboveGrid
// visual_row = target_row + gap_count (uniform offset above target),
// Falling.target_row = empty row, Falling.speed = 8.0
// Validates: Requirement 17.3
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnUpdate: SpawnPosition_VisualRowAboveGrid", "[block_spawn_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_full_blackboard(bb);

    // Column 0: rows 0 through 6 (row 7 empty)
    for (int row = 0; row < 7; ++row) {
        create_block(em, storage, 0, row, "red");
    }

    // Fill all other columns completely
    for (int col = 1; col < 8; ++col) {
        for (int row = 0; row < 8; ++row) {
            create_block(em, storage, col, row, "blue");
        }
    }

    // Record existing entities
    std::unordered_set<Entity> existing;
    auto gp_before = storage.entities_with_component<GridPosition>();
    for (Entity e : gp_before) {
        existing.insert(e);
    }

    BlockSpawnSystem system;
    system.update(em, storage, bb);

    // Find the newly created entity
    auto gp_after = storage.entities_with_component<GridPosition>();
    Entity new_entity = 0;
    bool found = false;
    for (Entity e : gp_after) {
        if (existing.find(e) == existing.end()) {
            new_entity = e;
            found = true;
            break;
        }
    }

    REQUIRE(found);

    auto gp = storage.get_component<GridPosition>(new_entity);
    REQUIRE(gp.has_value());
    CHECK(gp->get().visual_row == 8.0f);  // target_row(7) + gap_count(1)

    auto fall = storage.get_component<Falling>(new_entity);
    REQUIRE(fall.has_value());
    CHECK(fall->get().target_row == 7);    // the empty row
    CHECK(fall->get().speed == 8.0f);      // physics.fall_speed
}

// -----------------------------------------------------------------------
// 7.4 FullBoard_NoSpawn
// All 64 entities → no new entities
// Validates: Requirement 17.4
// -----------------------------------------------------------------------
TEST_CASE("BlockSpawnUpdate: FullBoard_NoSpawn", "[block_spawn_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_full_blackboard(bb);

    // Fill all columns completely (8 cols × 8 rows = 64 entities)
    for (int col = 0; col < 8; ++col) {
        for (int row = 0; row < 8; ++row) {
            create_block(em, storage, col, row, "red");
        }
    }

    size_t count_before = em.active_count();

    BlockSpawnSystem system;
    system.update(em, storage, bb);

    size_t count_after = em.active_count();
    CHECK(count_after == count_before);
}
