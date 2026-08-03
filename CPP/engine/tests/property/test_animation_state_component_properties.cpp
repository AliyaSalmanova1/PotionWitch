/**
 * Property-based tests for AnimationState component storage round-trip.
 *
 * Verifies that AnimationState values survive add/get round-trips and
 * updates across many random inputs.
 *
 * Testing Framework: Catch2 v3
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 2.1, 15.1, 15.2, 15.3
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include <random>
#include <string>
#include <vector>

static constexpr int NUM_OUTER_TESTS = 10;
static constexpr int NUM_INNER_TESTS = 5;

/// Helper: pick a random state name from a fixed set
static std::string random_state(std::mt19937& gen) {
    static const std::vector<std::string> states = {
        "idle", "highlighted", "destroying", "spawning"
    };
    std::uniform_int_distribution<int> dist(0, static_cast<int>(states.size()) - 1);
    return states[dist(gen)];
}

TEST_CASE("Property: AnimationState round-trip", "[animation_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);
    std::uniform_int_distribution<int> bool_dist(0, 1);

    EntityManager em;
    ComponentStorage storage;
    Entity e = em.create_entity();

    std::string current = random_state(gen);
    std::string previous = random_state(gen);
    bool changed = static_cast<bool>(bool_dist(gen));

    storage.add_component<AnimationState>(e, AnimationState{current, previous, changed});

    auto retrieved = storage.get_component<AnimationState>(e);
    REQUIRE(retrieved.has_value());
    REQUIRE(retrieved->get().current_state == current);
    REQUIRE(retrieved->get().previous_state == previous);
    REQUIRE(retrieved->get().state_changed == changed);

    // Update and re-add
    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        std::string new_current = random_state(gen);
        std::string new_previous = random_state(gen);
        bool new_changed = static_cast<bool>(bool_dist(gen));

        storage.add_component<AnimationState>(e,
            AnimationState{new_current, new_previous, new_changed});

        auto updated = storage.get_component<AnimationState>(e);
        REQUIRE(updated.has_value());
        REQUIRE(updated->get().current_state == new_current);
        REQUIRE(updated->get().previous_state == new_previous);
        REQUIRE(updated->get().state_changed == new_changed);
    }
}
