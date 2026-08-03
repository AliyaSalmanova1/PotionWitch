/**
 * Property-based tests for grid component storage and destruction pipeline.
 *
 * These tests verify universal properties for the four new grid components:
 * GridPosition round-trip, BlockType round-trip, Matched add/remove inverse,
 * Falling round-trip, and destruction pipeline cleanup.
 *
 * Testing Framework: Catch2 v3
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 1.1, 1.2, 1.3, 2.1, 2.2, 2.3, 3.1, 3.2,
 *                      4.1, 4.2, 5.1, 5.2, 5.3, 5.4,
 *                      6.1, 6.2, 6.3, 6.4, 17.1, 17.2, 17.3, 17.4, 19.1
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/destruction.hpp"
#include <random>
#include <string>
#include <vector>

static constexpr int NUM_OUTER_TESTS = 10;
static constexpr int NUM_INNER_TESTS = 5;

/// Helper: pick a random gem color string from a fixed set
static std::string random_gem_color(std::mt19937& gen) {
    static const std::vector<std::string> colors = {
        "red", "blue", "green", "yellow", "purple", "orange",
        "cyan", "magenta", "white", "pink"
    };
    std::uniform_int_distribution<int> dist(0, static_cast<int>(colors.size()) - 1);
    return colors[dist(gen)];
}

TEST_CASE("Property: GridPosition round-trip", "[grid_component]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> col_dist(0, 15);
    std::uniform_int_distribution<int> row_dist(0, 15);
    std::uniform_real_distribution<float> vr_dist(0.0f, 15.0f);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;

        int col = col_dist(gen);
        int row = row_dist(gen);
        float visual_row = vr_dist(gen);

        Entity e = em.create_entity();
        storage.add_component<GridPosition>(e, GridPosition{col, row, visual_row});

        auto retrieved = storage.get_component<GridPosition>(e);
        REQUIRE(retrieved.has_value());
        REQUIRE(retrieved->get().col == col);
        REQUIRE(retrieved->get().row == row);
        REQUIRE(retrieved->get().visual_row == visual_row);
    }
}

TEST_CASE("Property: BlockType round-trip", "[grid_component]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> ci_dist(0, 7);
    std::uniform_int_distribution<int> sel_dist(0, 1);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;

        std::string gem_color = random_gem_color(gen);
        int color_index = ci_dist(gen);
        bool is_selected = static_cast<bool>(sel_dist(gen));

        Entity e = em.create_entity();
        storage.add_component<BlockType>(e, BlockType{gem_color, color_index, is_selected});

        auto retrieved = storage.get_component<BlockType>(e);
        REQUIRE(retrieved.has_value());
        REQUIRE(retrieved->get().gem_color == gem_color);
        REQUIRE(retrieved->get().color_index == color_index);
        REQUIRE(retrieved->get().is_selected == is_selected);
    }
}

TEST_CASE("Property: Matched add/remove inverse", "[grid_component]") {
    auto _iter = GENERATE(take(NUM_OUTER_TESTS, random(0, 1)));
    (void)_iter;

    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();
    storage.add_component<Matched>(e, Matched{});

    REQUIRE(storage.has_component<Matched>(e));

    storage.remove_component<Matched>(e);

    REQUIRE_FALSE(storage.has_component<Matched>(e));
}

TEST_CASE("Property: Falling round-trip", "[grid_component]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> tr_dist(0, 15);
    std::uniform_real_distribution<float> sp_dist(0.1f, 20.0f);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;

        int target_row = tr_dist(gen);
        float speed = sp_dist(gen);

        Entity e = em.create_entity();
        storage.add_component<Falling>(e, Falling{target_row, speed});

        auto retrieved = storage.get_component<Falling>(e);
        REQUIRE(retrieved.has_value());
        REQUIRE(retrieved->get().target_row == target_row);
        REQUIRE(retrieved->get().speed == speed);
    }
}

TEST_CASE("Property: Destruction pipeline removes all four new grid components", "[grid_component]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> col_dist(0, 15);
    std::uniform_int_distribution<int> row_dist(0, 15);
    std::uniform_real_distribution<float> vr_dist(0.0f, 15.0f);
    std::uniform_int_distribution<int> ci_dist(0, 7);
    std::uniform_int_distribution<int> tr_dist(0, 15);
    std::uniform_real_distribution<float> sp_dist(0.1f, 20.0f);

    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();

    // Add all four new components with random values
    storage.add_component<GridPosition>(e, GridPosition{
        col_dist(gen), row_dist(gen), vr_dist(gen)
    });
    storage.add_component<BlockType>(e, BlockType{
        random_gem_color(gen), ci_dist(gen), false
    });
    storage.add_component<Matched>(e, Matched{});
    storage.add_component<Falling>(e, Falling{
        tr_dist(gen), sp_dist(gen)
    });

    // Mark for destruction
    storage.add_component<DestroyRequest>(e, DestroyRequest{});

    destroy_marked_entities(em, storage);

    REQUIRE_FALSE(storage.has_component<GridPosition>(e));
    REQUIRE_FALSE(storage.has_component<BlockType>(e));
    REQUIRE_FALSE(storage.has_component<Matched>(e));
    REQUIRE_FALSE(storage.has_component<Falling>(e));
    REQUIRE_FALSE(em.is_alive(e));
}
