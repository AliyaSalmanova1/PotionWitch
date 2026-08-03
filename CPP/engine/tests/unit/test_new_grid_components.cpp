/**
 * Unit tests for new grid components (GridPosition, BlockType, Matched, Falling)
 *
 * These tests verify component storage round-trip behavior for the four
 * new components added in the grid-and-blocks spec.
 *
 * Requirements tested: 15.1, 15.2, 15.3, 15.4
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"

// -----------------------------------------------------------------------
// 1. GridPosition round-trip: add {3, 5, 5.0f}, retrieve, verify fields
// Validates: Requirement 15.1
// -----------------------------------------------------------------------
TEST_CASE("GridPositionRoundTrip", "[grid_components]") {
    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{3, 5, 5.0f});

    auto retrieved = storage.get_component<GridPosition>(e);
    REQUIRE(retrieved.has_value());
    CHECK(retrieved->get().col == 3);
    CHECK(retrieved->get().row == 5);
    CHECK(retrieved->get().visual_row == 5.0f);
}

// -----------------------------------------------------------------------
// 2. BlockType round-trip: add {"red", 2, true}, retrieve, verify fields
// Validates: Requirement 15.2
// -----------------------------------------------------------------------
TEST_CASE("BlockTypeRoundTrip", "[grid_components]") {
    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();
    storage.add_component<BlockType>(e, BlockType{"red", 2, true});

    auto retrieved = storage.get_component<BlockType>(e);
    REQUIRE(retrieved.has_value());
    CHECK(retrieved->get().gem_color == "red");
    CHECK(retrieved->get().color_index == 2);
    CHECK(retrieved->get().is_selected == true);
}

// -----------------------------------------------------------------------
// 3. Matched add/has/remove: add Matched{}, verify has=true, remove, verify has=false
// Validates: Requirement 15.3
// -----------------------------------------------------------------------
TEST_CASE("MatchedAddHasRemove", "[grid_components]") {
    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();
    storage.add_component<Matched>(e, Matched{});

    CHECK(storage.has_component<Matched>(e) == true);

    storage.remove_component<Matched>(e);

    CHECK(storage.has_component<Matched>(e) == false);
}

// -----------------------------------------------------------------------
// 4. Falling round-trip: add {3, 12.0f}, retrieve, verify fields
// Validates: Requirement 15.4
// -----------------------------------------------------------------------
TEST_CASE("FallingRoundTrip", "[grid_components]") {
    EntityManager em;
    ComponentStorage storage;

    Entity e = em.create_entity();
    storage.add_component<Falling>(e, Falling{3, 12.0f});

    auto retrieved = storage.get_component<Falling>(e);
    REQUIRE(retrieved.has_value());
    CHECK(retrieved->get().target_row == 3);
    CHECK(retrieved->get().speed == 12.0f);
}
