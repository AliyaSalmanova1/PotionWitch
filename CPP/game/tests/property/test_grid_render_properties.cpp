/**
 * Property-based tests for GridRenderSystem grid-to-world mapping.
 *
 * These tests verify universal properties for the grid-to-world coordinate
 * conversion: formula invariant, column monotonicity, and row monotonicity.
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 7.1, 7.2, 7.3, 7.4, 16.4, 16.5, 16.6
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include <catch2/catch_approx.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/grid_render_system.hpp"
#include <random>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

// ============================================================================
// Property 5: Grid-to-world formula invariant
// Feature: 080-05-grid-and-blocks, Property 5: Grid-to-world formula invariant
//
// **Validates: Requirements 7.1, 7.2, 7.3, 7.4, 16.4**
//
// For any valid grid configuration (cell_size in 16..128, offset_x in
// -500.0..500.0, offset_y in -500.0..500.0) and valid GridPosition values
// (col in 0..15, row in 0..15, visual_row equal to row as float), after
// the GridRenderSystem updates, Position.x shall equal
// offset_x + col * cell_size and Position.y shall equal
// offset_y + visual_row * cell_size.
// ============================================================================
TEST_CASE("Property: grid-to-world formula invariant", "[grid_render]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> cs_dist(16, 128);
    std::uniform_real_distribution<float> off_dist(-500.0f, 500.0f);
    std::uniform_int_distribution<int> col_dist(0, 15);
    std::uniform_int_distribution<int> row_dist(0, 15);

    int cell_size = cs_dist(gen);
    float offset_x = off_dist(gen);
    float offset_y = off_dist(gen);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        bb.set<float>("grid.offset_x", offset_x);
        bb.set<float>("grid.offset_y", offset_y);
        bb.set<int>("grid.cell_size", cell_size);

        int col = col_dist(gen);
        int row = row_dist(gen);
        float visual_row = static_cast<float>(row);

        Entity e = em.create_entity();
        storage.add_component<GridPosition>(e, GridPosition{col, row, visual_row});
        storage.add_component<Position>(e, Position{0.0f, 0.0f});

        GridRenderSystem system;
        system.update(storage, bb);

        auto pos = storage.get_component<Position>(e);
        REQUIRE(pos.has_value());

        float expected_x = offset_x + static_cast<float>(col * cell_size);
        float expected_y = offset_y + visual_row * static_cast<float>(cell_size);

        CHECK(pos->get().x == Catch::Approx(expected_x));
        CHECK(pos->get().y == Catch::Approx(expected_y));
    }
}

// ============================================================================
// Property 6: Grid-to-world column monotonicity
// Feature: 080-05-grid-and-blocks, Property 6: Column monotonicity
//
// **Validates: Requirements 7.3, 16.5**
//
// For any valid grid configuration and two GridPosition values where
// col_a < col_b and visual_row values are equal, after the
// GridRenderSystem updates, Position.x for col_a shall be less than
// Position.x for col_b.
// ============================================================================
TEST_CASE("Property: grid-to-world column monotonicity", "[grid_render]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> cs_dist(16, 128);
    std::uniform_real_distribution<float> off_dist(-500.0f, 500.0f);
    std::uniform_int_distribution<int> col_dist(0, 14);  // max 14 so col_b can be col_a+1..15
    std::uniform_int_distribution<int> row_dist(0, 15);

    int cell_size = cs_dist(gen);
    float offset_x = off_dist(gen);
    float offset_y = off_dist(gen);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        bb.set<float>("grid.offset_x", offset_x);
        bb.set<float>("grid.offset_y", offset_y);
        bb.set<int>("grid.cell_size", cell_size);

        int col_a = col_dist(gen);
        std::uniform_int_distribution<int> col_b_dist(col_a + 1, 15);
        int col_b = col_b_dist(gen);

        int row = row_dist(gen);
        float visual_row = static_cast<float>(row);

        Entity e_a = em.create_entity();
        storage.add_component<GridPosition>(e_a, GridPosition{col_a, row, visual_row});
        storage.add_component<Position>(e_a, Position{0.0f, 0.0f});

        Entity e_b = em.create_entity();
        storage.add_component<GridPosition>(e_b, GridPosition{col_b, row, visual_row});
        storage.add_component<Position>(e_b, Position{0.0f, 0.0f});

        GridRenderSystem system;
        system.update(storage, bb);

        auto pos_a = storage.get_component<Position>(e_a);
        auto pos_b = storage.get_component<Position>(e_b);
        REQUIRE(pos_a.has_value());
        REQUIRE(pos_b.has_value());

        CHECK(pos_a->get().x < pos_b->get().x);
    }
}

// ============================================================================
// Property 7: Grid-to-world row monotonicity
// Feature: 080-05-grid-and-blocks, Property 7: Row monotonicity
//
// **Validates: Requirements 7.4, 16.6**
//
// For any valid grid configuration and two GridPosition values where
// visual_row_a < visual_row_b and col values are equal, after the
// GridRenderSystem updates, Position.y for visual_row_a shall be less
// than Position.y for visual_row_b.
// ============================================================================
TEST_CASE("Property: grid-to-world row monotonicity", "[grid_render]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> cs_dist(16, 128);
    std::uniform_real_distribution<float> off_dist(-500.0f, 500.0f);
    std::uniform_int_distribution<int> col_dist(0, 15);
    std::uniform_real_distribution<float> vr_dist(0.0f, 14.0f);  // max 14 so vr_b can be larger

    int cell_size = cs_dist(gen);
    float offset_x = off_dist(gen);
    float offset_y = off_dist(gen);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;

        bb.set<float>("grid.offset_x", offset_x);
        bb.set<float>("grid.offset_y", offset_y);
        bb.set<int>("grid.cell_size", cell_size);

        int col = col_dist(gen);

        float vr_a = vr_dist(gen);
        // Ensure vr_b > vr_a by adding at least 0.1
        std::uniform_real_distribution<float> vr_b_dist(vr_a + 0.1f, 15.0f);
        float vr_b = vr_b_dist(gen);

        Entity e_a = em.create_entity();
        storage.add_component<GridPosition>(e_a, GridPosition{col, 0, vr_a});
        storage.add_component<Position>(e_a, Position{0.0f, 0.0f});

        Entity e_b = em.create_entity();
        storage.add_component<GridPosition>(e_b, GridPosition{col, 0, vr_b});
        storage.add_component<Position>(e_b, Position{0.0f, 0.0f});

        GridRenderSystem system;
        system.update(storage, bb);

        auto pos_a = storage.get_component<Position>(e_a);
        auto pos_b = storage.get_component<Position>(e_b);
        REQUIRE(pos_a.has_value());
        REQUIRE(pos_b.has_value());

        CHECK(pos_a->get().y < pos_b->get().y);
    }
}
