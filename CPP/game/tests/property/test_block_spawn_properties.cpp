/**
 * Property-based tests for BlockSpawnSystem board population invariants.
 *
 * These tests verify universal properties for the block spawn system:
 * full population count, position uniqueness, and valid colors.
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 8.1, 8.2, 8.3, 18.1, 18.2, 18.3
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/block_spawn_system.hpp"
#include <random>
#include <set>
#include <string>
#include <vector>
#include <algorithm>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

/// Helper: set up Blackboard with given grid dimensions and standard atlas config
static void setup_blackboard(Blackboard& bb, int rows, int cols) {
    bb.set<int>("grid.rows", rows);
    bb.set<int>("grid.cols", cols);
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

// ============================================================================
// Property 8: Board full population count
// Feature: 080-05-grid-and-blocks, Property 8: Board full population
//
// **Validates: Requirements 8.1, 18.1**
//
// For any random seed and valid grid dimensions (rows in 4..12, cols in
// 4..12), after the BlockSpawnSystem runs initial_spawn, the total number
// of entities with GridPosition components shall equal rows * cols.
// ============================================================================
TEST_CASE("Property: board full population", "[block_spawn]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> dim_dist(4, 12);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int rows = dim_dist(gen);
        int cols = dim_dist(gen);

        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb, rows, cols);

        BlockSpawnSystem system;
        system.initial_spawn(em, storage, bb);

        auto entities = storage.entities_with_component<GridPosition>();
        CHECK(static_cast<int>(entities.size()) == rows * cols);
    }
}

// ============================================================================
// Property 9: Board position uniqueness
// Feature: 080-05-grid-and-blocks, Property 9: Board position uniqueness
//
// **Validates: Requirements 8.2, 18.2**
//
// For any random seed, after the BlockSpawnSystem runs initial_spawn,
// no two entities shall have the same (col, row) pair in their
// GridPosition components.
// ============================================================================
TEST_CASE("Property: board position uniqueness", "[block_spawn]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> dim_dist(4, 12);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int rows = dim_dist(gen);
        int cols = dim_dist(gen);

        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb, rows, cols);

        BlockSpawnSystem system;
        system.initial_spawn(em, storage, bb);

        auto entities = storage.entities_with_component<GridPosition>();
        std::set<std::pair<int, int>> positions;

        for (Entity e : entities) {
            auto gp = storage.get_component<GridPosition>(e);
            REQUIRE(gp.has_value());
            auto result = positions.insert({gp->get().col, gp->get().row});
            CHECK(result.second);
        }
    }
}

// ============================================================================
// Property 10: Board valid colors
// Feature: 080-05-grid-and-blocks, Property 10: Board valid colors
//
// **Validates: Requirements 8.3, 18.3**
//
// For any random seed, after the BlockSpawnSystem runs initial_spawn,
// every entity's BlockType.gem_color shall be a member of the
// grid.gem_colors list stored in the Blackboard.
// ============================================================================
TEST_CASE("Property: board valid colors", "[block_spawn]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> dim_dist(4, 12);

    std::vector<std::string> valid_colors = {
        "red", "blue", "green", "yellow", "purple", "orange"
    };

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int rows = dim_dist(gen);
        int cols = dim_dist(gen);

        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb, rows, cols);

        BlockSpawnSystem system;
        system.initial_spawn(em, storage, bb);

        auto entities = storage.entities_with_component<BlockType>();
        for (Entity e : entities) {
            auto bt = storage.get_component<BlockType>(e);
            REQUIRE(bt.has_value());
            bool found = std::find(valid_colors.begin(), valid_colors.end(),
                                   bt->get().gem_color) != valid_colors.end();
            CHECK(found);
        }
    }
}
