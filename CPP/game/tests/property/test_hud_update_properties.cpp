/**
 * Property-based tests for HudUpdateSystem formatting invariants.
 *
 * These tests verify universal properties for the HUD update system
 * across many randomly generated game state values:
 * - Numeric HUD text formatting (score and moves)
 * - Game-state overlay determined by game state string
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 3.2, 4.1, 6.1, 6.2, 6.3, 11.4, 11.5, 11.6, 11.7, 11.8
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/hud_update_system.hpp"
#include <random>
#include <string>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

/// Helper: create a HUD entity with Text and ScreenPosition, register on Blackboard
static Entity create_hud_entity(EntityManager& em, ComponentStorage& storage,
                                Blackboard& bb, const std::string& id) {
    Entity e = em.create_entity();
    storage.add_component<Text>(e, Text{"", "default.ttf", 20.0f, {255, 255, 255, 255}});
    storage.add_component<ScreenPosition>(e, ScreenPosition{0.0f, 0.0f});
    bb.set<Entity>("entity.id." + id, e);
    return e;
}

// ============================================================================
// Property 1: Numeric HUD text formatting
// Feature: 080-11-hud-polish, Property 1: Numeric HUD text formatting
//
// **Validates: Requirements 3.2, 4.1, 11.4, 11.5**
//
// For any non-negative integer score value and any non-negative integer moves
// value, after HudUpdateSystem updates, the Text content of hud_score shall
// equal "Score: " + to_string(score) and the Text content of hud_moves shall
// equal "Moves: " + to_string(moves).
// ============================================================================
TEST_CASE("Property: numeric HUD text formatting", "[hud_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);
    std::uniform_int_distribution<int> score_dist(0, 999999);
    std::uniform_int_distribution<int> moves_dist(0, 100);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        Entity score_entity = create_hud_entity(em, storage, bb, "hud_score");
        Entity moves_entity = create_hud_entity(em, storage, bb, "hud_moves");

        int score = score_dist(gen);
        int moves = moves_dist(gen);

        bb.set<int>("game.score", score);
        bb.set<int>("game.moves_remaining", moves);

        HudUpdateSystem system;
        system.update(storage, bb);

        auto score_text = storage.get_component<Text>(score_entity);
        REQUIRE(score_text.has_value());
        CHECK(score_text->get().content == "Score: " + std::to_string(score));

        auto moves_text = storage.get_component<Text>(moves_entity);
        REQUIRE(moves_text.has_value());
        CHECK(moves_text->get().content == "Moves: " + std::to_string(moves));
    }
}

// ============================================================================
// Property 2: Game-state overlay determined by game state
// Feature: 080-11-hud-polish, Property 2: Game-state overlay determined by game state
//
// **Validates: Requirements 6.1, 6.2, 6.3, 11.6, 11.7, 11.8**
//
// For any combination of score and moves values:
// - When game.state equals "level_complete", the Text content of hud_game_state
//   shall equal "LEVEL COMPLETE!".
// - When game.state equals "game_over", the Text content of hud_game_state
//   shall equal "GAME OVER".
// - When game.state equals "playing", the Text content of hud_game_state
//   shall equal "".
// ============================================================================
TEST_CASE("Property: game-state overlay", "[hud_update]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);
    std::uniform_int_distribution<int> score_dist(0, 999999);
    std::uniform_int_distribution<int> moves_dist(0, 100);

    // State strings and their expected overlay text
    struct StateExpectation {
        std::string state;
        std::string expected;
    };
    std::vector<StateExpectation> states = {
        {"level_complete", "LEVEL COMPLETE!"},
        {"game_over", "GAME OVER"},
        {"playing", ""}
    };

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        for (const auto& [state, expected] : states) {
            EntityManager em;
            ComponentStorage storage;
            Blackboard bb;

            Entity state_entity = create_hud_entity(em, storage, bb, "hud_game_state");

            int score = score_dist(gen);
            int moves = moves_dist(gen);

            bb.set<int>("game.score", score);
            bb.set<int>("game.moves_remaining", moves);
            bb.set<std::string>("game.state", state);

            HudUpdateSystem system;
            system.update(storage, bb);

            auto text = storage.get_component<Text>(state_entity);
            REQUIRE(text.has_value());
            CHECK(text->get().content == expected);
        }
    }
}
