/**
 * Property-based tests for GameStateSystem invariants.
 *
 * These tests verify universal properties across many randomly generated
 * game state configurations:
 * - Objective conservation invariant
 * - Single move per frame invariant
 * - State transition consistency
 * - Terminal state immutability
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 6.1, 6.2, 6.3, 16.4, 4.2, 5.1, 17.1, 17.2,
 *                      7.1, 7.2, 7.4, 18.1, 18.2, 18.3,
 *                      5.2, 6.4, 7.3, 19.1
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/game_state_system.hpp"
#include <random>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

// All possible gem colors
static const std::vector<std::string> ALL_COLORS = {
    "red", "blue", "green", "yellow", "purple", "orange"
};

/// Helper: set up a random level config in Blackboard and call init_level
static std::vector<std::string> setup_random_level(
    Blackboard& bb, GameStateSystem& system, std::mt19937& gen, int level_num)
{
    std::uniform_int_distribution<int> obj_count_dist(1, 4);
    std::uniform_int_distribution<int> target_dist(5, 30);
    std::uniform_int_distribution<int> moves_dist(5, 30);
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(ALL_COLORS.size()) - 1);

    int num_objectives = obj_count_dist(gen);
    int moves = moves_dist(gen);

    std::string prefix = "levels." + std::to_string(level_num);
    bb.set<std::string>(prefix + ".name", "Random Level");
    bb.set<int>(prefix + ".moves", moves);
    bb.set<int>(prefix + ".objective_count", num_objectives);

    // Pick unique colors for objectives
    std::vector<std::string> shuffled = ALL_COLORS;
    std::shuffle(shuffled.begin(), shuffled.end(), gen);

    std::vector<std::string> chosen_colors;
    for (int i = 0; i < num_objectives; ++i) {
        std::string color = shuffled[i];
        int target = target_dist(gen);
        std::string obj_prefix = prefix + ".objective." + std::to_string(i);
        bb.set<std::string>(obj_prefix + ".type", color);
        bb.set<int>(obj_prefix + ".target", target);
        chosen_colors.push_back(color);
    }

    system.init_level(level_num, bb);
    return chosen_colors;
}

/// Helper: create an entity with DestroyRequest and BlockType
static Entity create_destroyed_gem(EntityManager& em, ComponentStorage& storage,
                                   const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<DestroyRequest>(e, DestroyRequest{});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

/// Helper: create random destroyed gems, returns count per color
static std::unordered_map<std::string, int> create_random_destroyed_gems(
    EntityManager& em, ComponentStorage& storage, std::mt19937& gen,
    int min_count, int max_count)
{
    std::uniform_int_distribution<int> count_dist(min_count, max_count);
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(ALL_COLORS.size()) - 1);

    int count = count_dist(gen);
    std::unordered_map<std::string, int> destroyed_counts;

    for (int i = 0; i < count; ++i) {
        const std::string& color = ALL_COLORS[color_dist(gen)];
        create_destroyed_gem(em, storage, color);
        destroyed_counts[color]++;
    }

    return destroyed_counts;
}

// ============================================================================
// Property 1: Objective conservation invariant
// Feature: 080-09-game-state, Property 1: Objective conservation invariant
//
// **Validates: Requirements 6.1, 6.2, 6.3, 16.4**
//
// For any randomly generated destruction pattern, after GameStateSystem update:
// - collected_after == collected_before + destroyed_count_of_that_color
// - target_after == max(0, target_before - destroyed_count_of_that_color)
// - target_after >= 0
// ============================================================================
TEST_CASE("Property: objective conservation", "[game_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        GameStateSystem system;

        auto chosen_colors = setup_random_level(bb, system, gen, 1);

        // Record objective state before
        std::unordered_map<std::string, int> target_before;
        std::unordered_map<std::string, int> collected_before;
        for (const auto& color : chosen_colors) {
            target_before[color] = bb.get<int>("game.objective." + color + ".target");
            collected_before[color] = bb.get<int>("game.objective." + color + ".collected");
        }

        // Create random destroyed gems
        auto destroyed_counts = create_random_destroyed_gems(em, storage, gen, 1, 10);

        system.update(storage, bb);

        // Verify conservation for each objective color
        for (const auto& color : chosen_colors) {
            int t_after = bb.get<int>("game.objective." + color + ".target");
            int c_after = bb.get<int>("game.objective." + color + ".collected");
            int destroyed = destroyed_counts.count(color) ? destroyed_counts.at(color) : 0;

            CHECK(c_after == collected_before[color] + destroyed);

            int expected_target = std::max(0, target_before[color] - destroyed);
            CHECK(t_after == expected_target);

            CHECK(t_after >= 0);
        }
    }
}

// ============================================================================
// Property 2: Single move per frame invariant
// Feature: 080-09-game-state, Property 2: Single move per frame invariant
//
// **Validates: Requirements 4.2, 5.1, 17.1, 17.2**
//
// When destroyed gems exist: moves_remaining decreases by exactly 1.
// When no destroyed gems exist: moves_remaining is unchanged.
// ============================================================================
TEST_CASE("Property: single move per frame", "[game_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        GameStateSystem system;

        setup_random_level(bb, system, gen, 1);

        int moves_before = bb.get<int>("game.moves_remaining");

        // Sub-case A: move exists (create 1-20 destroyed gems)
        {
            EntityManager em_a;
            ComponentStorage storage_a;
            Blackboard bb_a = bb;  // copy state

            // We need a fresh init since bb_a is a copy
            // Actually, just use the same bb and re-init after
            std::uniform_int_distribution<int> count_dist(1, 20);
            std::uniform_int_distribution<int> color_dist(0, static_cast<int>(ALL_COLORS.size()) - 1);
            int count = count_dist(gen);
            for (int i = 0; i < count; ++i) {
                create_destroyed_gem(em, storage, ALL_COLORS[color_dist(gen)]);
            }

            system.update(storage, bb);

            CHECK(bb.get<int>("game.moves_remaining") == moves_before - 1);
        }

        // Re-init for sub-case B
        setup_random_level(bb, system, gen, 1);
        moves_before = bb.get<int>("game.moves_remaining");

        // Sub-case B: no move (empty storage)
        {
            EntityManager em_b;
            ComponentStorage storage_b;

            system.update(storage_b, bb);

            CHECK(bb.get<int>("game.moves_remaining") == moves_before);
        }
    }
}

// ============================================================================
// Property 3: State transition consistency
// Feature: 080-09-game-state, Property 3: State transition consistency
//
// **Validates: Requirements 7.1, 7.2, 7.4, 18.1, 18.2, 18.3**
//
// After update:
// - "level_complete" → all objective targets <= 0
// - "game_over" → moves_remaining <= 0 AND at least one target > 0
// - "playing" → moves_remaining > 0
// ============================================================================
TEST_CASE("Property: state transition consistency", "[game_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        GameStateSystem system;

        auto chosen_colors = setup_random_level(bb, system, gen, 1);

        // Create random destroyed gems
        create_random_destroyed_gems(em, storage, gen, 1, 10);

        system.update(storage, bb);

        std::string state = bb.get<std::string>("game.state");
        int moves = bb.get<int>("game.moves_remaining");

        if (state == "level_complete") {
            for (const auto& color : chosen_colors) {
                int target = bb.get<int>("game.objective." + color + ".target");
                CHECK(target <= 0);
            }
        } else if (state == "game_over") {
            CHECK(moves <= 0);

            bool any_target_positive = false;
            for (const auto& color : chosen_colors) {
                int target = bb.get<int>("game.objective." + color + ".target");
                if (target > 0) {
                    any_target_positive = true;
                    break;
                }
            }
            CHECK(any_target_positive);
        } else if (state == "playing") {
            CHECK(moves > 0);
        } else {
            FAIL("Unknown state: " + state);
        }
    }
}

// ============================================================================
// Property 4: Terminal state immutability
// Feature: 080-09-game-state, Property 4: Terminal state immutability
//
// **Validates: Requirements 5.2, 6.4, 7.3, 19.1**
//
// When state is "level_complete" or "game_over", update with destroyed
// entities SHALL NOT change any game state values.
// ============================================================================
TEST_CASE("Property: terminal state immutability", "[game_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> terminal_dist(0, 1);

    Blackboard bb;
    GameStateSystem system;

    auto chosen_colors = setup_random_level(bb, system, gen, 1);

    // Set terminal state
    std::string terminal_state = terminal_dist(gen) == 0 ? "level_complete" : "game_over";
    bb.set<std::string>("game.state", terminal_state);

    // Record all state values
    int moves_snapshot = bb.get<int>("game.moves_remaining");
    std::unordered_map<std::string, int> target_snapshot;
    std::unordered_map<std::string, int> collected_snapshot;
    for (const auto& color : chosen_colors) {
        target_snapshot[color] = bb.get<int>("game.objective." + color + ".target");
        collected_snapshot[color] = bb.get<int>("game.objective." + color + ".collected");
    }

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;

        // Create random destroyed gems
        create_random_destroyed_gems(em, storage, gen, 1, 10);

        system.update(storage, bb);

        // Verify nothing changed
        CHECK(bb.get<std::string>("game.state") == terminal_state);
        CHECK(bb.get<int>("game.moves_remaining") == moves_snapshot);

        for (const auto& color : chosen_colors) {
            CHECK(bb.get<int>("game.objective." + color + ".target") == target_snapshot[color]);
            CHECK(bb.get<int>("game.objective." + color + ".collected") == collected_snapshot[color]);
        }
    }
}
