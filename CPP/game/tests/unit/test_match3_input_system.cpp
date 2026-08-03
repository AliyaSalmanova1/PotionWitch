/**
 * Unit tests for Match3InputSystem
 *
 * These tests verify that the Match3InputSystem correctly converts
 * world-space mouse clicks to grid coordinates and selects matched
 * entities.
 *
 * Requirements tested: 18.1, 18.2, 18.3, 18.4, 19.1, 19.2, 19.3, 19.4
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/match3_input_system.hpp"

/// Helper: set up Blackboard with default grid config
/// offset_x=48.0, offset_y=48.0, cell_size=64, rows=8, cols=8
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<float>("grid.offset_x", 48.0f);
    bb.set<float>("grid.offset_y", 48.0f);
    bb.set<int>("grid.cell_size", 64);
}

/// Helper: create a block entity at (col, row) with a given gem_color
static Entity create_block(EntityManager& em, ComponentStorage& storage,
                           int col, int row, const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{col, row, float(row)});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

// -----------------------------------------------------------------------
// 9.1 WorldToGrid_CenterCell00: center of cell (0,0) at world (80,80)
// Validates: Requirement 18.1
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: WorldToGrid_CenterCell00", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Center of cell (0,0): offset_x + 0*64 + 32 = 80.0
    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 80.0);
    bb.set<double>("mouse.y", 80.0);

    Entity e = create_block(em, storage, 0, 0, "red");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 9.2 WorldToGrid_CenterCell77: center of cell (7,7) at world (528,528)
// Validates: Requirement 18.2
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: WorldToGrid_CenterCell77", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Center of cell (7,7): offset_x + 7*64 + 32 = 48 + 448 + 32 = 528.0
    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 528.0);
    bb.set<double>("mouse.y", 528.0);

    Entity e = create_block(em, storage, 7, 7, "blue");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 9.3 WorldToGrid_CellBoundary: exact boundary of cell (0,0) at (48,48)
// Validates: Requirement 18.3
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: WorldToGrid_CellBoundary", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Exact boundary: offset_x + 0*cell_size = 48.0
    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 48.0);
    bb.set<double>("mouse.y", 48.0);

    Entity e = create_block(em, storage, 0, 0, "green");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 9.4 WorldToGrid_OutOfBounds: negative coordinates → no selection
// Validates: Requirement 18.4
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: WorldToGrid_OutOfBounds", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", -10.0);
    bb.set<double>("mouse.y", -10.0);

    Entity e = create_block(em, storage, 0, 0, "red");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == false);
}

// -----------------------------------------------------------------------
// 9.5 ClickOnMatchedEntity: click on Matched+BlockType → is_selected=true
// Validates: Requirement 19.1
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: ClickOnMatchedEntity", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Center of cell (2,3): offset_x + 2*64 + 32 = 48 + 128 + 32 = 208.0
    //                        offset_y + 3*64 + 32 = 48 + 192 + 32 = 272.0
    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 208.0);
    bb.set<double>("mouse.y", 272.0);

    Entity e = create_block(em, storage, 2, 3, "yellow");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 9.6 ClickOnUnmatchedEntity: click on BlockType without Matched → still selects
// (BoardUpdateSystem checks Matched status; Match3InputSystem just selects)
// Validates: Requirement 19.2
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: ClickOnUnmatchedEntity", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Center of cell (2,3)
    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 208.0);
    bb.set<double>("mouse.y", 272.0);

    Entity e = create_block(em, storage, 2, 3, "yellow");
    // No Matched component added — but click should still select

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 9.7 ClickOutsideGrid: click at (1000,1000) → beyond grid bounds
// Validates: Requirement 19.3
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: ClickOutsideGrid", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    bb.set<bool>("mouse.clicked", true);
    bb.set<double>("mouse.x", 1000.0);
    bb.set<double>("mouse.y", 1000.0);

    Entity e = create_block(em, storage, 0, 0, "red");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == false);
}

// -----------------------------------------------------------------------
// 9.8 NoClick: mouse.clicked=false → no selection regardless of position
// Validates: Requirement 19.4
// -----------------------------------------------------------------------
TEST_CASE("Match3Input: NoClick", "[match3_input]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Position over cell (0,0) but no click
    bb.set<bool>("mouse.clicked", false);
    bb.set<double>("mouse.x", 80.0);
    bb.set<double>("mouse.y", 80.0);

    Entity e = create_block(em, storage, 0, 0, "red");
    storage.add_component<Matched>(e, Matched{});

    Match3InputSystem system;
    system.update(storage, bb);

    auto bt = storage.get_component<BlockType>(e);
    CHECK(bt->get().is_selected == false);
}
