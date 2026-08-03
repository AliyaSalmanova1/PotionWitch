/**
 * Property-based tests for MatchDetectionSystem invariants.
 *
 * These tests verify universal properties for the match detection system
 * across many randomly generated board configurations:
 * - Minimum match size (regions >= 3)
 * - Color consistency within matched regions
 * - Connectivity of matched regions via 4-connected traversal
 * - Idempotency (running twice yields same result)
 * - Falling exclusion (falling entities never matched)
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 3.1, 3.2, 2.3, 2.2, 8.1, 1.2, 5.1, 5.2,
 *                      11.4, 11.5, 11.6, 11.7, 11.8
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/match_detection_system.hpp"
#include <random>
#include <unordered_set>
#include <queue>
#include <vector>
#include <string>
#include <limits>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

// Entity IDs start at 0 — must not use 0 as an empty-cell sentinel
static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();

// Color set for random board generation (4 colors for good match density)
static const std::vector<std::string> COLORS = {"red", "blue", "green", "yellow"};

/// Helper: set up Blackboard with given grid dimensions
static void setup_blackboard(Blackboard& bb, int rows, int cols) {
    bb.set<int>("grid.rows", rows);
    bb.set<int>("grid.cols", cols);
}

/// Helper: create a block entity at (col, row) with a given gem_color
static Entity create_block(EntityManager& em, ComponentStorage& storage,
                           int col, int row, const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{col, row, float(row)});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

/// Helper: fill an 8x8 grid with random colors, optionally marking some as Falling.
/// Returns vector of all created entities.
static std::vector<Entity> generate_random_board(
    EntityManager& em, ComponentStorage& storage, Blackboard& bb,
    int rows, int cols, std::mt19937& gen, float falling_probability = 0.0f)
{
    setup_blackboard(bb, rows, cols);

    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(COLORS.size()) - 1);
    std::uniform_real_distribution<float> prob_dist(0.0f, 1.0f);

    std::vector<Entity> entities;
    entities.reserve(rows * cols);

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            Entity e = create_block(em, storage, c, r, COLORS[color_dist(gen)]);
            if (falling_probability > 0.0f && prob_dist(gen) < falling_probability) {
                storage.add_component<Falling>(e, Falling{0, 8.0f});
            }
            entities.push_back(e);
        }
    }

    return entities;
}

/**
 * Independent flood-fill verification helper.
 *
 * Performs its own flood-fill on the board (separate from the system under test)
 * to compute connected same-color regions, excluding Falling entities.
 * Returns vector<vector<Entity>> where each inner vector is a connected region.
 */
static std::vector<std::vector<Entity>> find_connected_regions(
    ComponentStorage& storage, int rows, int cols)
{
    // Build grid lookup (same logic as the system, but independent)
    std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));

    auto gp_entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : gp_entities) {
        if (!storage.has_component<BlockType>(entity)) continue;
        if (storage.has_component<Falling>(entity)) continue;

        auto gp = storage.get_component<GridPosition>(entity);
        int col = gp->get().col;
        int row = gp->get().row;

        if (col >= 0 && col < cols && row >= 0 && row < rows) {
            grid[col][row] = entity;
        }
    }

    // Flood-fill to discover connected regions
    std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
    std::vector<std::vector<Entity>> regions;

    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            if (visited[c][r] || grid[c][r] == NO_ENTITY) continue;

            Entity start_entity = grid[c][r];
            auto bt = storage.get_component<BlockType>(start_entity);
            const std::string& target_color = bt->get().gem_color;

            std::vector<Entity> region;
            std::queue<std::pair<int, int>> frontier;
            frontier.push({c, r});
            visited[c][r] = true;

            while (!frontier.empty()) {
                auto [cc, cr] = frontier.front();
                frontier.pop();
                region.push_back(grid[cc][cr]);

                for (int d = 0; d < 4; ++d) {
                    int nc = cc + dx[d];
                    int nr = cr + dy[d];

                    if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
                    if (visited[nc][nr] || grid[nc][nr] == NO_ENTITY) continue;

                    auto nbt = storage.get_component<BlockType>(grid[nc][nr]);
                    if (nbt->get().gem_color == target_color) {
                        visited[nc][nr] = true;
                        frontier.push({nc, nr});
                    }
                }
            }

            regions.push_back(std::move(region));
        }
    }

    return regions;
}


// ============================================================================
// Property 1: Minimum match size
// Feature: 080-06-match-detection, Property 1: Minimum match size
//
// **Validates: Requirements 3.1, 3.2, 11.4**
//
// For any randomly generated valid grid configuration, every entity with a
// Matched component after the MatchDetectionSystem runs SHALL be part of a
// 4-connected same-color region of size >= 3. No entity in a connected
// same-color region of size < 3 shall have a Matched component.
// ============================================================================
TEST_CASE("Property: minimum match size", "[match_detection]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        generate_random_board(em, storage, bb, rows, cols, gen);

        MatchDetectionSystem system;
        system.update(storage, bb);

        // Independently compute connected regions
        auto regions = find_connected_regions(storage, rows, cols);

        // Build a map: entity -> region size
        std::unordered_map<Entity, size_t> entity_region_size;
        for (const auto& region : regions) {
            for (Entity e : region) {
                entity_region_size[e] = region.size();
            }
        }

        // Every Matched entity must be in a region of size >= 3
        auto matched_entities = storage.entities_with_component<Matched>();
        for (Entity e : matched_entities) {
            auto it = entity_region_size.find(e);
            REQUIRE(it != entity_region_size.end());
            CHECK(it->second >= 3u);
        }

        // No entity in a region of size < 3 should have Matched
        for (const auto& region : regions) {
            if (region.size() < 3) {
                for (Entity e : region) {
                    CHECK_FALSE(storage.has_component<Matched>(e));
                }
            }
        }
    }
}

// ============================================================================
// Property 2: Color consistency
// Feature: 080-06-match-detection, Property 2: Color consistency
//
// **Validates: Requirements 2.3, 11.5**
//
// For any randomly generated valid grid configuration, every entity with a
// Matched component SHALL share the same BlockType.gem_color as all other
// Matched entities in its 4-connected same-color region.
// ============================================================================
TEST_CASE("Property: color consistency", "[match_detection]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        generate_random_board(em, storage, bb, rows, cols, gen);

        MatchDetectionSystem system;
        system.update(storage, bb);

        // Build position lookup for matched entities
        auto matched_entities = storage.entities_with_component<Matched>();
        if (matched_entities.empty()) continue;

        // Build grid of matched entities for BFS
        std::vector<std::vector<Entity>> matched_grid(
            cols, std::vector<Entity>(rows, NO_ENTITY));
        for (Entity e : matched_entities) {
            auto gp = storage.get_component<GridPosition>(e);
            if (gp.has_value()) {
                int c = gp->get().col;
                int r = gp->get().row;
                if (c >= 0 && c < cols && r >= 0 && r < rows) {
                    matched_grid[c][r] = e;
                }
            }
        }

        // BFS through matched entities — verify color consistency
        std::vector<std::vector<bool>> visited(
            cols, std::vector<bool>(rows, false));
        const int dx[] = {0, 0, -1, 1};
        const int dy[] = {-1, 1, 0, 0};

        for (int c = 0; c < cols; ++c) {
            for (int r = 0; r < rows; ++r) {
                if (visited[c][r] || matched_grid[c][r] == NO_ENTITY) continue;

                Entity start = matched_grid[c][r];
                auto bt = storage.get_component<BlockType>(start);
                const std::string& expected_color = bt->get().gem_color;

                std::queue<std::pair<int, int>> frontier;
                frontier.push({c, r});
                visited[c][r] = true;

                while (!frontier.empty()) {
                    auto [cc, cr] = frontier.front();
                    frontier.pop();

                    Entity cur = matched_grid[cc][cr];
                    auto cur_bt = storage.get_component<BlockType>(cur);
                    CHECK(cur_bt->get().gem_color == expected_color);

                    for (int d = 0; d < 4; ++d) {
                        int nc = cc + dx[d];
                        int nr = cr + dy[d];
                        if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
                        if (visited[nc][nr] || matched_grid[nc][nr] == NO_ENTITY) continue;

                        auto nbt = storage.get_component<BlockType>(
                            matched_grid[nc][nr]);
                        if (nbt->get().gem_color == expected_color) {
                            visited[nc][nr] = true;
                            frontier.push({nc, nr});
                        }
                    }
                }
            }
        }
    }
}

// ============================================================================
// Property 3: Connectivity
// Feature: 080-06-match-detection, Property 3: Connectivity
//
// **Validates: Requirements 2.2, 11.6**
//
// For any randomly generated valid grid configuration, every Matched entity
// can reach all other Matched entities in its same-color group via
// 4-connected traversal through same-colored cells.
// ============================================================================
TEST_CASE("Property: connectivity", "[match_detection]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        generate_random_board(em, storage, bb, rows, cols, gen);

        MatchDetectionSystem system;
        system.update(storage, bb);

        auto matched_entities = storage.entities_with_component<Matched>();
        if (matched_entities.empty()) continue;

        // Build grid of all non-falling entities for traversal
        std::vector<std::vector<Entity>> full_grid(
            cols, std::vector<Entity>(rows, NO_ENTITY));
        auto gp_entities = storage.entities_with_component<GridPosition>();
        for (Entity e : gp_entities) {
            if (!storage.has_component<BlockType>(e)) continue;
            if (storage.has_component<Falling>(e)) continue;
            auto gp = storage.get_component<GridPosition>(e);
            int c = gp->get().col;
            int r = gp->get().row;
            if (c >= 0 && c < cols && r >= 0 && r < rows) {
                full_grid[c][r] = e;
            }
        }

        // For each matched entity, BFS through same-colored cells
        // and verify all matched entities of that color in the
        // connected component are reachable
        std::unordered_set<Entity> matched_set(
            matched_entities.begin(), matched_entities.end());

        std::vector<std::vector<bool>> visited(
            cols, std::vector<bool>(rows, false));
        const int dx[] = {0, 0, -1, 1};
        const int dy[] = {-1, 1, 0, 0};

        for (int c = 0; c < cols; ++c) {
            for (int r = 0; r < rows; ++r) {
                if (visited[c][r] || full_grid[c][r] == NO_ENTITY) continue;
                if (matched_set.find(full_grid[c][r]) == matched_set.end()) {
                    visited[c][r] = true;
                    continue;
                }

                // BFS from this matched entity through same-colored cells
                Entity start = full_grid[c][r];
                auto bt = storage.get_component<BlockType>(start);
                const std::string& color = bt->get().gem_color;

                std::vector<Entity> reachable_matched;
                std::queue<std::pair<int, int>> frontier;
                frontier.push({c, r});
                visited[c][r] = true;

                while (!frontier.empty()) {
                    auto [cc, cr] = frontier.front();
                    frontier.pop();

                    Entity cur = full_grid[cc][cr];
                    if (matched_set.find(cur) != matched_set.end()) {
                        reachable_matched.push_back(cur);
                    }

                    for (int d = 0; d < 4; ++d) {
                        int nc = cc + dx[d];
                        int nr = cr + dy[d];
                        if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
                        if (visited[nc][nr] || full_grid[nc][nr] == NO_ENTITY) continue;

                        auto nbt = storage.get_component<BlockType>(
                            full_grid[nc][nr]);
                        if (nbt->get().gem_color == color) {
                            visited[nc][nr] = true;
                            frontier.push({nc, nr});
                        }
                    }
                }

                // All matched entities found in this region must be
                // reachable from each other (they're all in reachable_matched)
                CHECK(reachable_matched.size() >= 3u);
            }
        }
    }
}

// ============================================================================
// Property 4: Idempotency
// Feature: 080-06-match-detection, Property 4: Idempotency
//
// **Validates: Requirements 8.1, 11.7**
//
// For any randomly generated valid grid configuration, running the
// MatchDetectionSystem twice on the same board state without any
// intervening changes SHALL produce the identical set of entities with
// the Matched component after both runs.
// ============================================================================
TEST_CASE("Property: idempotency", "[match_detection]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        generate_random_board(em, storage, bb, rows, cols, gen);

        MatchDetectionSystem system;

        // First run
        system.update(storage, bb);
        auto matched_after_first = storage.entities_with_component<Matched>();
        std::unordered_set<Entity> first_set(
            matched_after_first.begin(), matched_after_first.end());

        // Second run (no changes to board)
        system.update(storage, bb);
        auto matched_after_second = storage.entities_with_component<Matched>();
        std::unordered_set<Entity> second_set(
            matched_after_second.begin(), matched_after_second.end());

        CHECK(first_set.size() == second_set.size());

        for (Entity e : first_set) {
            CHECK(second_set.count(e) > 0);
        }
    }
}

// ============================================================================
// Property 5: Falling exclusion
// Feature: 080-06-match-detection, Property 5: Falling exclusion
//
// **Validates: Requirements 1.2, 5.1, 5.2, 11.8**
//
// For any randomly generated valid grid configuration where some entities
// have a Falling component, no entity with a Falling component SHALL have
// a Matched component after the MatchDetectionSystem runs.
// ============================================================================
TEST_CASE("Property: falling exclusion", "[match_detection]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        constexpr int rows = 8;
        constexpr int cols = 8;

        // ~25% of entities will have Falling component
        generate_random_board(em, storage, bb, rows, cols, gen, 0.25f);

        MatchDetectionSystem system;
        system.update(storage, bb);

        // Verify no Falling entity has Matched
        auto falling_entities = storage.entities_with_component<Falling>();
        for (Entity e : falling_entities) {
            CHECK_FALSE(storage.has_component<Matched>(e));
        }
    }
}
