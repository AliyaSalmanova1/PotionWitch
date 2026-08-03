/**
 * Unit tests for BoardUpdateSystem
 *
 * These tests verify that the BoardUpdateSystem correctly collects
 * match groups, awards score, attaches DestroyRequest, and cleans
 * up selection state.
 *
 * Requirements tested: 21.1, 21.2, 21.3, 21.4, 21.5, 21.6, 22.1, 22.2
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/board_update_system.hpp"
#include "engine/gamedata_loader.hpp"
#include <fstream>
#include <cstdio>
#include <string>

/// Helper: set up Blackboard with grid dimensions and scoring table
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<int>("scoring.3_match", 100);
    bb.set<int>("scoring.4_match", 200);
    bb.set<int>("scoring.5_match", 400);
    bb.set<int>("scoring.6_match", 800);
    bb.set<int>("scoring.7_match", 1600);
    bb.set<int>("game.score", 0);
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
// 10.1 ThreeBlockGroupDestroyed: 3 same-colored blocks → all destroyed, score=100
// Validates: Requirement 21.1
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: ThreeBlockGroupDestroyed", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // 3 red blocks in a horizontal line
    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 1, 0, "red");
    Entity e2 = create_block(em, storage, 2, 0, "red");

    // All have Matched
    storage.add_component<Matched>(e0, Matched{});
    storage.add_component<Matched>(e1, Matched{});
    storage.add_component<Matched>(e2, Matched{});

    // Select one of them
    auto bt = storage.get_component<BlockType>(e0);
    bt->get().is_selected = true;

    BoardUpdateSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<DestroyRequest>(e0));
    CHECK(storage.has_component<DestroyRequest>(e1));
    CHECK(storage.has_component<DestroyRequest>(e2));
    CHECK(bb.get<int>("game.score") == 100);
}

// -----------------------------------------------------------------------
// 10.2 FiveBlockGroupDestroyed: 5 same-colored blocks in L-shape → all destroyed, score=400
// Validates: Requirement 21.2
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: FiveBlockGroupDestroyed", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // L-shape: (0,0), (1,0), (2,0), (0,1), (0,2)
    Entity e0 = create_block(em, storage, 0, 0, "blue");
    Entity e1 = create_block(em, storage, 1, 0, "blue");
    Entity e2 = create_block(em, storage, 2, 0, "blue");
    Entity e3 = create_block(em, storage, 0, 1, "blue");
    Entity e4 = create_block(em, storage, 0, 2, "blue");

    // All have Matched
    storage.add_component<Matched>(e0, Matched{});
    storage.add_component<Matched>(e1, Matched{});
    storage.add_component<Matched>(e2, Matched{});
    storage.add_component<Matched>(e3, Matched{});
    storage.add_component<Matched>(e4, Matched{});

    // Select one of them
    auto bt = storage.get_component<BlockType>(e0);
    bt->get().is_selected = true;

    BoardUpdateSystem system;
    system.update(storage, bb);

    CHECK(storage.has_component<DestroyRequest>(e0));
    CHECK(storage.has_component<DestroyRequest>(e1));
    CHECK(storage.has_component<DestroyRequest>(e2));
    CHECK(storage.has_component<DestroyRequest>(e3));
    CHECK(storage.has_component<DestroyRequest>(e4));
    CHECK(bb.get<int>("game.score") == 400);
}

// -----------------------------------------------------------------------
// 10.3 NoSelectionNoOp: no is_selected → no DestroyRequest, score=0
// Validates: Requirement 21.3
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: NoSelectionNoOp", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 1, 0, "red");
    Entity e2 = create_block(em, storage, 2, 0, "red");

    storage.add_component<Matched>(e0, Matched{});
    storage.add_component<Matched>(e1, Matched{});
    storage.add_component<Matched>(e2, Matched{});

    // None selected

    BoardUpdateSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<DestroyRequest>(e0));
    CHECK_FALSE(storage.has_component<DestroyRequest>(e1));
    CHECK_FALSE(storage.has_component<DestroyRequest>(e2));
    CHECK(bb.get<int>("game.score") == 0);
}

// -----------------------------------------------------------------------
// 10.4 SelectedWithoutMatchedNoOp: selected but no Matched → no destroy
// Validates: Requirement 21.4
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: SelectedWithoutMatchedNoOp", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e = create_block(em, storage, 0, 0, "red");
    // is_selected = true but no Matched component
    auto bt = storage.get_component<BlockType>(e);
    bt->get().is_selected = true;

    BoardUpdateSystem system;
    system.update(storage, bb);

    CHECK_FALSE(storage.has_component<DestroyRequest>(e));
    CHECK(bb.get<int>("game.score") == 0);
}

// -----------------------------------------------------------------------
// 10.5 SelectionCleanup: after update, all is_selected == false
// Validates: Requirement 21.5
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: SelectionCleanup", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e0 = create_block(em, storage, 0, 0, "red");
    Entity e1 = create_block(em, storage, 1, 0, "blue");
    Entity e2 = create_block(em, storage, 2, 0, "green");

    // Set is_selected on some
    auto bt0 = storage.get_component<BlockType>(e0);
    bt0->get().is_selected = true;
    auto bt2 = storage.get_component<BlockType>(e2);
    bt2->get().is_selected = true;

    BoardUpdateSystem system;
    system.update(storage, bb);

    // All should have is_selected == false after update
    auto check0 = storage.get_component<BlockType>(e0);
    auto check1 = storage.get_component<BlockType>(e1);
    auto check2 = storage.get_component<BlockType>(e2);
    CHECK(check0->get().is_selected == false);
    CHECK(check1->get().is_selected == false);
    CHECK(check2->get().is_selected == false);
}

// -----------------------------------------------------------------------
// 10.6 OnlyClickedGroupDestroyed: two groups, one clicked → only that group destroyed
// Validates: Requirement 21.6
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: OnlyClickedGroupDestroyed", "[board_update]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    // Red group at row 0: (0,0), (1,0), (2,0)
    Entity r0 = create_block(em, storage, 0, 0, "red");
    Entity r1 = create_block(em, storage, 1, 0, "red");
    Entity r2 = create_block(em, storage, 2, 0, "red");

    storage.add_component<Matched>(r0, Matched{});
    storage.add_component<Matched>(r1, Matched{});
    storage.add_component<Matched>(r2, Matched{});

    // Blue group at row 4: (4,4), (5,4), (6,4)
    Entity b0 = create_block(em, storage, 4, 4, "blue");
    Entity b1 = create_block(em, storage, 5, 4, "blue");
    Entity b2 = create_block(em, storage, 6, 4, "blue");

    storage.add_component<Matched>(b0, Matched{});
    storage.add_component<Matched>(b1, Matched{});
    storage.add_component<Matched>(b2, Matched{});

    // Select only one entity in the red group
    auto bt = storage.get_component<BlockType>(r0);
    bt->get().is_selected = true;

    BoardUpdateSystem system;
    system.update(storage, bb);

    // Red group should be destroyed
    CHECK(storage.has_component<DestroyRequest>(r0));
    CHECK(storage.has_component<DestroyRequest>(r1));
    CHECK(storage.has_component<DestroyRequest>(r2));

    // Blue group should NOT be destroyed
    CHECK_FALSE(storage.has_component<DestroyRequest>(b0));
    CHECK_FALSE(storage.has_component<DestroyRequest>(b1));
    CHECK_FALSE(storage.has_component<DestroyRequest>(b2));

    // Score should be 100 (3_match for the red group only)
    CHECK(bb.get<int>("game.score") == 100);
}

// -----------------------------------------------------------------------
// 10.7 ScoringLoaderWithSection: JSON with scoring → Blackboard keys set
// Validates: Requirement 22.1
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: ScoringLoaderWithSection", "[board_update]") {
    // Create a temporary JSON file with scoring section
    std::string tmp_path = "test_scoring_loader_with.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "width": 640, "height": 640 },
            "scoring": {
                "3_match": 100,
                "4_match": 200,
                "5_match": 400,
                "6_match": 800,
                "7_match": 1600
            }
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    load_game_data(tmp_path, em, storage, bb);

    CHECK(bb.get<int>("scoring.3_match") == 100);
    CHECK(bb.get<int>("scoring.4_match") == 200);
    CHECK(bb.get<int>("scoring.5_match") == 400);
    CHECK(bb.get<int>("scoring.6_match") == 800);
    CHECK(bb.get<int>("scoring.7_match") == 1600);

    // Clean up temp file
    std::remove(tmp_path.c_str());
}

// -----------------------------------------------------------------------
// 10.8 ScoringLoaderWithoutSection: JSON without scoring → no error, no keys
// Validates: Requirement 22.2
// -----------------------------------------------------------------------
TEST_CASE("BoardUpdate: ScoringLoaderWithoutSection", "[board_update]") {
    // Create a temporary JSON file without scoring section
    std::string tmp_path = "test_scoring_loader_without.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "width": 640, "height": 640 }
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    // Should not throw
    load_game_data(tmp_path, em, storage, bb);

    CHECK_FALSE(bb.has("scoring.3_match"));
    CHECK_FALSE(bb.has("scoring.4_match"));
    CHECK_FALSE(bb.has("scoring.5_match"));
    CHECK_FALSE(bb.has("scoring.6_match"));
    CHECK_FALSE(bb.has("scoring.7_match"));

    // Clean up temp file
    std::remove(tmp_path.c_str());
}
