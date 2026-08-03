/**
 * Property-based tests for BlockPhysicsSystem and BlockSpawnSystem.update
 * invariants.
 *
 * These tests verify universal properties across many randomly generated
 * board configurations:
 * - No floating blocks after physics settling
 * - Full board after spawning
 * - Grid position uniqueness after settling
 * - Falling monotonicity (visual_row never increases)
 * - Fall speed consistency (delta matches speed*dt or clamped)
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 1.3, 2.1, 3.1, 3.2, 3.3, 5.1, 5.2, 8.3,
 *                      19.4, 20.1, 21.1, 22.1, 22.2, 23.1, 23.2
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include <catch2/catch_approx.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/block_physics_system.hpp"
#include "game/block_spawn_system.hpp"
#include <random>
#include <limits>
#include <algorithm>
#include <vector>
#include <set>
#include <string>
#include <cmath>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();

// Color set for random board generation
static const std::vector<std::string> COLORS = {"red", "blue", "green", "yellow", "purple", "orange"};

/// Helper: set up Blackboard with grid dimensions, physics, and full config
/// needed by both BlockPhysicsSystem and BlockSpawnSystem.update
static void setup_blackboard(Blackboard& bb, int rows, int cols,
                             float fall_speed, double delta_time) {
    bb.set<int>("grid.rows", rows);
    bb.set<int>("grid.cols", cols);
    bb.set<int>("grid.cell_size", 64);
    bb.set<float>("grid.offset_x", 48.0f);
    bb.set<float>("grid.offset_y", 48.0f);
    bb.set<std::vector<std::string>>("grid.gem_colors", COLORS);
    bb.set<std::string>("atlas.filename", "gems_atlas.png");
    bb.set<int>("atlas.frame_width", 64);
    bb.set<int>("atlas.frame_height", 64);
    bb.set<int>("atlas.columns", 8);
    bb.set<float>("physics.fall_speed", fall_speed);
    bb.set<double>("delta_time", delta_time);
}

/// Helper: create a block entity at (col, row) with a given gem_color
static Entity create_block(EntityManager& em, ComponentStorage& storage,
                           int col, int row, const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{col, row, static_cast<float>(row)});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

/// Fill column col with static blocks at every row except skip_row so
/// BlockPhysicsSystem gap detection (phase 2) does not run on that column.
static void fill_column_for_falling_test(EntityManager& em, ComponentStorage& storage,
                                         int col, int rows, int skip_row) {
    for (int row = 0; row < rows; ++row) {
        if (row == skip_row) continue;
        create_block(em, storage, col, row, "blue");
    }
}

/// Helper: generate a full 8x8 board, then randomly remove 10-30% of entities
/// to create gaps. Returns vector of remaining entity IDs.
static std::vector<Entity> generate_board_with_gaps(
    EntityManager& em, ComponentStorage& storage,
    int rows, int cols, std::mt19937& gen)
{
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(COLORS.size()) - 1);
    std::uniform_real_distribution<float> removal_rate(0.10f, 0.30f);
    std::uniform_real_distribution<float> prob_dist(0.0f, 1.0f);

    float rate = removal_rate(gen);

    std::vector<Entity> all_entities;
    all_entities.reserve(rows * cols);

    for (int col = 0; col < cols; ++col) {
        for (int row = 0; row < rows; ++row) {
            Entity e = create_block(em, storage, col, row, COLORS[color_dist(gen)]);
            all_entities.push_back(e);
        }
    }

    // Remove a random subset to create gaps
    std::vector<Entity> remaining;
    for (Entity e : all_entities) {
        if (prob_dist(gen) < rate) {
            // Remove this entity's components to simulate destruction
            storage.remove_component<GridPosition>(e);
            storage.remove_component<BlockType>(e);
        } else {
            remaining.push_back(e);
        }
    }

    return remaining;
}

/// Helper: run BlockPhysicsSystem in a loop until no Falling entities remain
/// or max_iterations is reached. Uses a fixed delta_time per iteration.
static void run_physics_until_settled(BlockPhysicsSystem& sys,
                                      ComponentStorage& storage,
                                      Blackboard& bb,
                                      int max_iterations = 100) {
    for (int i = 0; i < max_iterations; ++i) {
        auto falling = storage.entities_with_component<Falling>();
        if (falling.empty()) break;
        sys.update(storage, bb);
    }
    // Run one more time to detect any new gaps after last landing
    sys.update(storage, bb);
    // Settle any newly created Falling
    for (int i = 0; i < max_iterations; ++i) {
        auto falling = storage.entities_with_component<Falling>();
        if (falling.empty()) break;
        sys.update(storage, bb);
    }
}

// ============================================================================
// Property 1: No floating blocks invariant
// Feature: 080-08-block-physics, Property 1: No floating blocks invariant
//
// **Validates: Requirements 1.3, 2.1, 5.1, 5.2, 19.4**
//
// For any randomly generated board configuration with gaps, after running
// BlockPhysicsSystem repeatedly until no Falling components remain, no
// block SHALL have an empty cell below it in the same column.
// ============================================================================
TEST_CASE("Property: no floating blocks invariant", "[block_physics]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, 8.0f, 0.016);

        generate_board_with_gaps(em, storage, rows, cols, gen);

        BlockPhysicsSystem system;
        run_physics_until_settled(system, storage, bb);

        // Build grid lookup from settled entities
        std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));
        auto gp_entities = storage.entities_with_component<GridPosition>();
        for (Entity e : gp_entities) {
            if (!storage.has_component<BlockType>(e)) continue;
            auto gp = storage.get_component<GridPosition>(e);
            int c = gp->get().col;
            int r = gp->get().row;
            if (c >= 0 && c < cols && r >= 0 && r < rows) {
                grid[c][r] = e;
            }
        }

        // Verify no floating blocks: for each occupied cell, all cells
        // below it in the same column must also be occupied
        for (int col = 0; col < cols; ++col) {
            for (int row = 0; row < rows; ++row) {
                if (grid[col][row] != NO_ENTITY) {
                    // All rows from 0 to row-1 must be occupied
                    for (int below = 0; below < row; ++below) {
                        CHECK(grid[col][below] != NO_ENTITY);
                    }
                }
            }
        }
    }
}

// ============================================================================
// Property 2: Full board after spawning
// Feature: 080-08-block-physics, Property 2: Full board after spawning
//
// **Validates: Requirements 8.3, 20.1**
//
// For any randomly generated board configuration with gaps, after running
// BlockPhysicsSystem until settled and then running BlockSpawnSystem.update,
// every column SHALL have exactly grid.rows entities with GridPosition in
// that column (counting both settled and falling entities).
// ============================================================================
TEST_CASE("Property: full board after spawning", "[block_physics]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, 8.0f, 0.016);

        generate_board_with_gaps(em, storage, rows, cols, gen);

        BlockPhysicsSystem physics;
        run_physics_until_settled(physics, storage, bb);

        BlockSpawnSystem spawner;
        spawner.update(em, storage, bb);

        // Count entities per column (including Falling)
        std::vector<int> col_counts(cols, 0);
        auto gp_entities = storage.entities_with_component<GridPosition>();
        for (Entity e : gp_entities) {
            if (!storage.has_component<BlockType>(e)) continue;
            auto gp = storage.get_component<GridPosition>(e);
            int c = gp->get().col;
            if (c >= 0 && c < cols) {
                col_counts[c]++;
            }
        }

        for (int col = 0; col < cols; ++col) {
            CHECK(col_counts[col] == rows);
        }
    }
}

// ============================================================================
// Property 3: Grid position uniqueness
// Feature: 080-08-block-physics, Property 3: Grid position uniqueness
//
// **Validates: Requirements 21.1**
//
// For any randomly generated board configuration, after running
// BlockPhysicsSystem until no Falling components remain, no two entities
// SHALL have the same (col, row) pair in their GridPosition components.
// ============================================================================
TEST_CASE("Property: grid position uniqueness", "[block_physics]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, 8.0f, 0.016);

        generate_board_with_gaps(em, storage, rows, cols, gen);

        BlockPhysicsSystem system;
        run_physics_until_settled(system, storage, bb);

        // Collect all (col, row) pairs — no duplicates allowed
        std::set<std::pair<int, int>> positions;
        auto gp_entities = storage.entities_with_component<GridPosition>();
        for (Entity e : gp_entities) {
            if (!storage.has_component<BlockType>(e)) continue;
            auto gp = storage.get_component<GridPosition>(e);
            int c = gp->get().col;
            int r = gp->get().row;
            auto result = positions.insert({c, r});
            CHECK(result.second);
        }
    }
}

// ============================================================================
// Property 4: Falling monotonicity
// Feature: 080-08-block-physics, Property 4: Falling monotonicity
//
// **Validates: Requirements 3.2, 3.3, 22.1, 22.2**
//
// For any block with a Falling component and positive delta_time, after
// one BlockPhysicsSystem update, visual_row SHALL be <= previous visual_row
// and >= target_row.
// ============================================================================
TEST_CASE("Property: falling monotonicity", "[block_physics]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> target_dist(0, 5);
    std::uniform_real_distribution<float> speed_dist(1.0f, 20.0f);
    std::uniform_real_distribution<double> dt_dist(0.001, 0.1);

    int target_row = target_dist(gen);
    float speed = speed_dist(gen);
    // visual_row must be above target_row
    std::uniform_real_distribution<float> vr_dist(
        static_cast<float>(target_row) + 0.1f,
        static_cast<float>(target_row) + 6.0f);
    float initial_visual_row = vr_dist(gen);
    // grid row matches visual_row (rounded up) so physics uses consistent row
    constexpr int rows = 8;
    int start_row = std::min(static_cast<int>(std::ceil(initial_visual_row)), rows - 1);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        double dt = dt_dist(gen);
        setup_blackboard(bb, rows, 8, speed, dt);

        // Full column — phase 2 gap detection must not run (properties test phase 1 only)
        fill_column_for_falling_test(em, storage, 0, rows, start_row);

        Entity e = em.create_entity();
        storage.add_component<GridPosition>(e, GridPosition{0, start_row, initial_visual_row});
        storage.add_component<BlockType>(e, BlockType{"red", 0, false});
        storage.add_component<Falling>(e, Falling{target_row, speed});

        float visual_row_before = initial_visual_row;

        BlockPhysicsSystem system;
        system.update(storage, bb);

        auto gp = storage.get_component<GridPosition>(e);
        REQUIRE(gp.has_value());
        float visual_row_after = gp->get().visual_row;

        // Monotonic descent: visual_row never increases
        CHECK(visual_row_after <= visual_row_before);

        // No overshoot: visual_row >= target_row
        CHECK(visual_row_after >= static_cast<float>(target_row));
    }
}

// ============================================================================
// Property 5: Fall speed consistency
// Feature: 080-08-block-physics, Property 5: Fall speed consistency
//
// **Validates: Requirements 3.1, 23.1, 23.2**
//
// For any block with a Falling component: if the unclamped result
// (visual_row - speed*dt) > target_row, the delta SHALL equal speed*dt
// within tolerance. If clamped, visual_row SHALL equal target_row.
// ============================================================================
TEST_CASE("Property: fall speed consistency", "[block_physics]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> target_dist(0, 5);
    std::uniform_real_distribution<float> speed_dist(1.0f, 20.0f);
    std::uniform_real_distribution<double> dt_dist(0.001, 0.1);

    int target_row = target_dist(gen);
    float speed = speed_dist(gen);
    // visual_row must be above target_row
    std::uniform_real_distribution<float> vr_dist(
        static_cast<float>(target_row) + 0.1f,
        static_cast<float>(target_row) + 6.0f);
    float initial_visual_row = vr_dist(gen);
    // grid row matches visual_row (rounded up) so physics uses consistent row
    constexpr int rows = 8;
    int start_row = std::min(static_cast<int>(std::ceil(initial_visual_row)), rows - 1);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        double dt = dt_dist(gen);
        setup_blackboard(bb, rows, 8, speed, dt);

        fill_column_for_falling_test(em, storage, 0, rows, start_row);

        Entity e = em.create_entity();
        storage.add_component<GridPosition>(e, GridPosition{0, start_row, initial_visual_row});
        storage.add_component<BlockType>(e, BlockType{"red", 0, false});
        storage.add_component<Falling>(e, Falling{target_row, speed});

        float visual_row_before = initial_visual_row;
        float expected_unclamped = visual_row_before - speed * static_cast<float>(dt);

        BlockPhysicsSystem system;
        system.update(storage, bb);

        auto gp = storage.get_component<GridPosition>(e);
        REQUIRE(gp.has_value());
        float visual_row_after = gp->get().visual_row;

        if (expected_unclamped > static_cast<float>(target_row)) {
            // Non-clamped case: delta should equal speed * dt
            float actual_delta = visual_row_before - visual_row_after;
            float expected_delta = speed * static_cast<float>(dt);
            CHECK(actual_delta == Catch::Approx(expected_delta).epsilon(1e-4f));
        } else {
            // Clamped case: visual_row should equal target_row
            CHECK(visual_row_after == Catch::Approx(static_cast<float>(target_row)));
        }
    }
}
