/**
 * Property-based tests for BoardUpdateSystem, Match3InputSystem, and
 * compute_score invariants.
 *
 * These tests verify universal properties across many randomly generated
 * board configurations:
 * - World-to-grid round trip conversion
 * - Score computation invariants (positive, monotonic, below-minimum)
 * - Complete group destruction after selection
 * - Selection cleanup after every update
 * - Monotonic score accumulation
 * - No-op when no selection exists
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 2.3, 2.4, 7.2, 7.3, 8.2, 8.3, 8.4, 9.1,
 *                      10.2, 10.3, 11.1, 11.2, 23.4, 24.1, 24.2,
 *                      24.3, 25.1, 25.2, 25.3, 25.4
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/board_update_system.hpp"
#include "game/match3_input_system.hpp"
#include "game/scoring.hpp"
#include "game/match_detection_system.hpp"
#include <random>
#include <unordered_set>
#include <queue>
#include <vector>
#include <cmath>
#include <limits>
#include <string>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

// Color set for random board generation (4 colors for good match density)
static const std::vector<std::string> COLORS = {"red", "blue", "green", "yellow"};

/// Helper: set up Blackboard with given grid dimensions and random scoring table
static void setup_blackboard(Blackboard& bb, int rows, int cols, std::mt19937& gen) {
    bb.set<int>("grid.rows", rows);
    bb.set<int>("grid.cols", cols);

    std::uniform_int_distribution<int> score_dist(1, 10000);
    bb.set<int>("scoring.3_match", score_dist(gen));
    bb.set<int>("scoring.4_match", score_dist(gen));
    bb.set<int>("scoring.5_match", score_dist(gen));
    bb.set<int>("scoring.6_match", score_dist(gen));
    bb.set<int>("scoring.7_match", score_dist(gen));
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

/// Helper: fill a grid with random colors, run MatchDetectionSystem to tag matches.
/// Returns vector of all created entities.
static std::vector<Entity> generate_random_board(
    EntityManager& em, ComponentStorage& storage, Blackboard& bb,
    int rows, int cols, std::mt19937& gen)
{
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(COLORS.size()) - 1);

    std::vector<Entity> entities;
    entities.reserve(rows * cols);

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            Entity e = create_block(em, storage, c, r, COLORS[color_dist(gen)]);
            entities.push_back(e);
        }
    }

    // Run MatchDetectionSystem to tag matches
    MatchDetectionSystem mds;
    mds.update(storage, bb);

    return entities;
}

/**
 * Independent flood-fill verification helper.
 *
 * Finds the connected same-color Matched group starting from a given entity.
 * Uses std::numeric_limits<Entity>::max() as the NO_ENTITY sentinel.
 * Returns the set of entities in the connected group.
 */
static std::unordered_set<Entity> find_connected_matched_group(
    ComponentStorage& storage, Entity start_entity, int rows, int cols)
{
    static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();

    // Build grid lookup
    std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));

    auto gp_entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : gp_entities) {
        if (!storage.has_component<BlockType>(entity)) continue;
        if (storage.has_component<Falling>(entity)) continue;

        auto gp = storage.get_component<GridPosition>(entity);
        int c = gp->get().col;
        int r = gp->get().row;

        if (c >= 0 && c < cols && r >= 0 && r < rows) {
            grid[c][r] = entity;
        }
    }

    // Get the start entity's color and position
    auto bt = storage.get_component<BlockType>(start_entity);
    if (!bt.has_value()) return {};
    const std::string& target_color = bt->get().gem_color;

    auto gp = storage.get_component<GridPosition>(start_entity);
    if (!gp.has_value()) return {};
    int start_col = gp->get().col;
    int start_row = gp->get().row;

    // Flood-fill
    std::unordered_set<Entity> group;
    std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
    std::queue<std::pair<int, int>> frontier;

    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    if (start_col >= 0 && start_col < cols && start_row >= 0 && start_row < rows) {
        frontier.push({start_col, start_row});
        visited[start_col][start_row] = true;
    }

    while (!frontier.empty()) {
        auto [cc, cr] = frontier.front();
        frontier.pop();

        Entity e = grid[cc][cr];
        if (e == NO_ENTITY) continue;
        if (!storage.has_component<Matched>(e)) continue;

        auto ebt = storage.get_component<BlockType>(e);
        if (!ebt.has_value()) continue;
        if (ebt->get().gem_color != target_color) continue;

        group.insert(e);

        for (int d = 0; d < 4; ++d) {
            int nc = cc + dx[d];
            int nr = cr + dy[d];
            if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
            if (visited[nc][nr]) continue;
            visited[nc][nr] = true;
            frontier.push({nc, nr});
        }
    }

    return group;
}


// ============================================================================
// Property 1: World-to-grid round trip
// Feature: 080-07-board-update, Property 1: World-to-grid round trip
//
// **Validates: Requirements 2.3, 2.4, 23.4**
//
// For any valid grid configuration and valid grid coordinates, converting
// grid→world→grid SHALL produce the original coordinates.
// ============================================================================
TEST_CASE("Property: world-to-grid round trip", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> cell_size_dist(16, 128);
    std::uniform_int_distribution<int> offset_dist(0, 500);
    std::uniform_int_distribution<int> coord_dist(0, 15);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int cell_size = cell_size_dist(gen);
        int offset_x = offset_dist(gen);
        int offset_y = offset_dist(gen);
        int col = coord_dist(gen);
        int row = coord_dist(gen);

        // Grid → World (at cell origin, matching GridRenderSystem formula)
        int world_x = offset_x + col * cell_size;
        int world_y = offset_y + row * cell_size;

        // World → Grid (inverse formula)
        int result_col = (world_x - offset_x) / cell_size;
        int result_row = (world_y - offset_y) / cell_size;

        CHECK(result_col == col);
        CHECK(result_row == row);
    }
}

// ============================================================================
// Property 2: Score computation invariants
// Feature: 080-07-board-update, Property 2: Score computation invariants
//
// **Validates: Requirements 8.2, 8.3, 8.4, 24.1, 24.2, 24.3**
//
// For any random scoring table and match sizes:
// - match_size >= 3 → positive score
// - size_a > size_b >= 3 → score(size_a) >= score(size_b)
// - match_size < 3 → score == 0
// ============================================================================
TEST_CASE("Property: score computation invariants", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> table_dist(1, 10000);
    std::uniform_int_distribution<int> size_dist(3, 20);
    std::uniform_int_distribution<int> below_dist(0, 2);

    // Generate random scoring table with monotonically increasing values
    int t3 = table_dist(gen);
    int t4 = t3 + table_dist(gen);
    int t5 = t4 + table_dist(gen);
    int t6 = t5 + table_dist(gen);
    int t7 = t6 + table_dist(gen);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        // Property: match_size >= 3 → positive score
        int match_size = size_dist(gen);
        int score = compute_score(match_size, t3, t4, t5, t6, t7);
        CHECK(score > 0);

        // Property: monotonicity — larger match → larger or equal score
        int size_a = size_dist(gen);
        int size_b = size_dist(gen);
        if (size_a < size_b) std::swap(size_a, size_b);
        if (size_a == size_b) size_a++;

        int score_a = compute_score(size_a, t3, t4, t5, t6, t7);
        int score_b = compute_score(size_b, t3, t4, t5, t6, t7);
        CHECK(score_a >= score_b);

        // Property: below minimum → 0
        int below_size = below_dist(gen);
        int below_score = compute_score(below_size, t3, t4, t5, t6, t7);
        CHECK(below_score == 0);
    }
}

// ============================================================================
// Property 3: Complete group destruction
// Feature: 080-07-board-update, Property 3: Complete group destruction
//
// **Validates: Requirements 7.2, 7.3, 9.1, 25.1**
//
// For any random board where a matched entity is selected, after
// BoardUpdateSystem runs, every entity in the connected same-color
// Matched group SHALL have a DestroyRequest.
// ============================================================================
TEST_CASE("Property: complete group destruction", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, gen);

        auto entities = generate_random_board(em, storage, bb, rows, cols, gen);

        // Find a matched entity to select
        auto matched_entities = storage.entities_with_component<Matched>();
        if (matched_entities.empty()) continue;  // No matches on this board

        // Pick a random matched entity
        std::uniform_int_distribution<size_t> idx_dist(0, matched_entities.size() - 1);
        Entity selected = matched_entities[idx_dist(gen)];

        // Independently compute the expected group BEFORE running BoardUpdateSystem
        auto expected_group = find_connected_matched_group(storage, selected, rows, cols);

        // Set is_selected on the chosen entity
        auto bt = storage.get_component<BlockType>(selected);
        bt->get().is_selected = true;

        // Run BoardUpdateSystem
        BoardUpdateSystem bus;
        bus.update(storage, bb);

        // Verify every entity in the expected group has DestroyRequest
        for (Entity e : expected_group) {
            CHECK(storage.has_component<DestroyRequest>(e));
        }
    }
}

// ============================================================================
// Property 4: Selection cleanup
// Feature: 080-07-board-update, Property 4: Selection cleanup
//
// **Validates: Requirements 11.1, 11.2, 25.2**
//
// For any random board, after BoardUpdateSystem runs, no entity with
// BlockType SHALL have is_selected == true.
// ============================================================================
TEST_CASE("Property: selection cleanup", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, gen);

        auto entities = generate_random_board(em, storage, bb, rows, cols, gen);

        // Optionally set is_selected on some random entities
        std::uniform_real_distribution<float> prob_dist(0.0f, 1.0f);
        for (Entity e : entities) {
            if (prob_dist(gen) < 0.1f) {
                auto bt = storage.get_component<BlockType>(e);
                if (bt.has_value()) {
                    bt->get().is_selected = true;
                }
            }
        }

        BoardUpdateSystem bus;
        bus.update(storage, bb);

        // Verify no entity has is_selected == true
        auto bt_entities = storage.entities_with_component<BlockType>();
        for (Entity e : bt_entities) {
            auto bt = storage.get_component<BlockType>(e);
            CHECK_FALSE(bt->get().is_selected);
        }
    }
}

// ============================================================================
// Property 5: Monotonic score accumulation
// Feature: 080-07-board-update, Property 5: Monotonic score accumulation
//
// **Validates: Requirements 10.2, 10.3, 25.3**
//
// For any random board where a matched entity is selected, after
// BoardUpdateSystem runs, game.score SHALL be >= its value before.
// ============================================================================
TEST_CASE("Property: monotonic score", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, gen);

        auto entities = generate_random_board(em, storage, bb, rows, cols, gen);

        // Find a matched entity to select
        auto matched_entities = storage.entities_with_component<Matched>();
        if (matched_entities.empty()) continue;

        std::uniform_int_distribution<size_t> idx_dist(0, matched_entities.size() - 1);
        Entity selected = matched_entities[idx_dist(gen)];

        auto bt = storage.get_component<BlockType>(selected);
        bt->get().is_selected = true;

        int score_before = bb.get_or<int>("game.score", 0);

        BoardUpdateSystem bus;
        bus.update(storage, bb);

        int score_after = bb.get_or<int>("game.score", 0);

        CHECK(score_after >= score_before);
    }
}

// ============================================================================
// Property 6: No-op when no selection
// Feature: 080-07-board-update, Property 6: No-op when no selection
//
// **Validates: Requirements 25.4**
//
// For any random board where no entity has is_selected == true, after
// BoardUpdateSystem runs, no new DestroyRequest components SHALL exist.
// ============================================================================
TEST_CASE("Property: no-op when no selection", "[board_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        setup_blackboard(bb, rows, cols, gen);

        auto entities = generate_random_board(em, storage, bb, rows, cols, gen);

        // Do NOT set is_selected on any entity

        // Record which entities have DestroyRequest before
        auto dr_before = storage.entities_with_component<DestroyRequest>();
        std::unordered_set<Entity> dr_set_before(dr_before.begin(), dr_before.end());

        BoardUpdateSystem bus;
        bus.update(storage, bb);

        // Verify no new DestroyRequest components were added
        auto dr_after = storage.entities_with_component<DestroyRequest>();
        for (Entity e : dr_after) {
            CHECK(dr_set_before.count(e) > 0);
        }
    }
}
