/**
 * Unit tests for MatchDetectionSystem
 *
 * These tests verify that the MatchDetectionSystem correctly identifies
 * match groups for known board configurations using 4-connected flood-fill.
 *
 * Requirements tested: 10.1, 10.2, 10.3, 10.4, 10.5, 10.6, 10.7, 10.8, 10.9
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/match_detection_system.hpp"

/// Helper: set up Blackboard with standard 8x8 grid dimensions
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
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
// 5.1 HorizontalMatch3: 3 same-colored blocks in a horizontal line
// Validates: Requirement 10.1
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: HorizontalMatch3", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 1, 0, "red");
    Entity e2 = create_block(em, storage, 2, 0, "red");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<Matched>(e0));
    CHECK(storage.has_component<Matched>(e1));
    CHECK(storage.has_component<Matched>(e2));
}

// -----------------------------------------------------------------------
// 5.2 VerticalMatch3: 3 same-colored blocks in a vertical line
// Validates: Requirement 10.2
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: VerticalMatch3", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "blue");
    Entity e1 = create_block(em, storage, 0, 1, "blue");
    Entity e2 = create_block(em, storage, 0, 2, "blue");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<Matched>(e0));
    CHECK(storage.has_component<Matched>(e1));
    CHECK(storage.has_component<Matched>(e2));
}

// -----------------------------------------------------------------------
// 5.3 LShapeMatch5: 5 same-colored blocks in an L-shape
// Validates: Requirement 10.3
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: LShapeMatch5", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "green");
    Entity e1 = create_block(em, storage, 1, 0, "green");
    Entity e2 = create_block(em, storage, 2, 0, "green");
    Entity e3 = create_block(em, storage, 0, 1, "green");
    Entity e4 = create_block(em, storage, 0, 2, "green");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<Matched>(e0));
    CHECK(storage.has_component<Matched>(e1));
    CHECK(storage.has_component<Matched>(e2));
    CHECK(storage.has_component<Matched>(e3));
    CHECK(storage.has_component<Matched>(e4));
}

// -----------------------------------------------------------------------
// 5.4 TwoBlocksNoMatch: 2 same-colored blocks — below minimum match size
// Validates: Requirement 10.4
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: TwoBlocksNoMatch", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "yellow");
    Entity e1 = create_block(em, storage, 1, 0, "yellow");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<Matched>(e0));
    CHECK_FALSE(storage.has_component<Matched>(e1));
}

// -----------------------------------------------------------------------
// 5.5 TwoSeparateGroups: two independent groups of 3 (different colors)
// Validates: Requirement 10.5
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: TwoSeparateGroups", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Red group
    Entity r0 = create_block(em, storage, 0, 0, "red");
    Entity r1 = create_block(em, storage, 1, 0, "red");
    Entity r2 = create_block(em, storage, 2, 0, "red");

    // Blue group
    Entity b0 = create_block(em, storage, 4, 4, "blue");
    Entity b1 = create_block(em, storage, 5, 4, "blue");
    Entity b2 = create_block(em, storage, 6, 4, "blue");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<Matched>(r0));
    CHECK(storage.has_component<Matched>(r1));
    CHECK(storage.has_component<Matched>(r2));
    CHECK(storage.has_component<Matched>(b0));
    CHECK(storage.has_component<Matched>(b1));
    CHECK(storage.has_component<Matched>(b2));
}

// -----------------------------------------------------------------------
// 5.6 FallingBlockExcluded: middle block has Falling — breaks the match
// Validates: Requirement 10.6
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: FallingBlockExcluded", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "green");
    Entity e1 = create_block(em, storage, 1, 0, "green");
    Entity e2 = create_block(em, storage, 2, 0, "green");

    // Add Falling to the middle block — excludes it from detection
    storage.add_component<Falling>(e1, Falling{0, 8.0f});

    MatchDetectionSystem system;
    system.update(storage, bb);

    // Remaining 2 blocks are below minimum match size
    CHECK_FALSE(storage.has_component<Matched>(e0));
    CHECK_FALSE(storage.has_component<Matched>(e1));
    CHECK_FALSE(storage.has_component<Matched>(e2));
}

// -----------------------------------------------------------------------
// 5.7 StaleMatchedRemoved: match forms, then breaks on second update
// Validates: Requirement 10.7
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: StaleMatchedRemoved", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 1, 0, "red");
    Entity e2 = create_block(em, storage, 2, 0, "red");

    MatchDetectionSystem system;

    // First update — all 3 should be matched
    system.update(storage, bb);
    REQUIRE(storage.has_component<Matched>(e0));
    REQUIRE(storage.has_component<Matched>(e1));
    REQUIRE(storage.has_component<Matched>(e2));

    // Change middle block's color to break the match
    auto bt = storage.get_component<BlockType>(e1);
    bt->get().gem_color = "blue";

    // Second update — match is broken, all Matched tags removed
    system.update(storage, bb);
    CHECK_FALSE(storage.has_component<Matched>(e0));
    CHECK_FALSE(storage.has_component<Matched>(e1));
    CHECK_FALSE(storage.has_component<Matched>(e2));
}

// -----------------------------------------------------------------------
// 5.8 EmptyGrid: no entities — no crash, no Matched
// Validates: Requirement 10.8
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: EmptyGrid", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    MatchDetectionSystem system;
    system.update(storage, bb);

    auto matched = storage.entities_with_component<Matched>();
    CHECK(matched.empty());
}

// -----------------------------------------------------------------------
// 5.9 DiagonalNotConnected: diagonal-only adjacency — no match
// Validates: Requirement 10.9
// -----------------------------------------------------------------------
TEST_CASE("MatchDetection: DiagonalNotConnected", "[match_detection]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "yellow");
    Entity e1 = create_block(em, storage, 1, 1, "yellow");
    Entity e2 = create_block(em, storage, 2, 2, "yellow");

    MatchDetectionSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<Matched>(e0));
    CHECK_FALSE(storage.has_component<Matched>(e1));
    CHECK_FALSE(storage.has_component<Matched>(e2));
}
