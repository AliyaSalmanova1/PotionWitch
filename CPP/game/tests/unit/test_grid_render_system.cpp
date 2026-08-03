/**
 * Unit tests for GridRenderSystem
 *
 * These tests verify the grid-to-world coordinate conversion using
 * known input/output pairs from the design document.
 *
 * Requirements tested: 13.1, 13.2, 13.3, 13.4
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/grid_render_system.hpp"

/// Helper: set up Blackboard with default grid config
static void setup_blackboard(Blackboard& bb) {
    bb.set<float>("grid.offset_x", 48.0f);
    bb.set<float>("grid.offset_y", 48.0f);
    bb.set<int>("grid.cell_size", 64);
}

// -----------------------------------------------------------------------
// 1. Origin position (0,0) → Position(48.0, 48.0)
// Validates: Requirement 13.1
// -----------------------------------------------------------------------
TEST_CASE("GridRenderSystem: origin position", "[grid_render]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{0, 0, 0.0f});
    storage.add_component<Position>(e, Position{0.0f, 0.0f});

    GridRenderSystem system;
    system.update(storage, bb);

    auto pos = storage.get_component<Position>(e);
    REQUIRE(pos.has_value());
    CHECK(pos->get().x == 48.0f);
    CHECK(pos->get().y == 48.0f);
}

// -----------------------------------------------------------------------
// 2. Far corner (7,7) → Position(496.0, 496.0)
// Validates: Requirement 13.2
// -----------------------------------------------------------------------
TEST_CASE("GridRenderSystem: far corner", "[grid_render]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{7, 7, 7.0f});
    storage.add_component<Position>(e, Position{0.0f, 0.0f});

    GridRenderSystem system;
    system.update(storage, bb);

    auto pos = storage.get_component<Position>(e);
    REQUIRE(pos.has_value());
    CHECK(pos->get().x == 496.0f);
    CHECK(pos->get().y == 496.0f);
}

// -----------------------------------------------------------------------
// 3. Fractional visual_row: col=3, visual_row=2.5 → Position(240.0, 208.0)
// Validates: Requirement 13.3
// -----------------------------------------------------------------------
TEST_CASE("GridRenderSystem: fractional visual_row", "[grid_render]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{3, 2, 2.5f});
    storage.add_component<Position>(e, Position{0.0f, 0.0f});

    GridRenderSystem system;
    system.update(storage, bb);

    auto pos = storage.get_component<Position>(e);
    REQUIRE(pos.has_value());
    CHECK(pos->get().x == 240.0f);
    CHECK(pos->get().y == 208.0f);
}

// -----------------------------------------------------------------------
// 4. Missing Position skipped — entity with GridPosition but no Position
// Validates: Requirement 13.4
// -----------------------------------------------------------------------
TEST_CASE("GridRenderSystem: missing Position skipped", "[grid_render]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_blackboard(bb);

    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{3, 5, 5.0f});
    // Intentionally no Position component

    GridRenderSystem system;
    // Should not crash or throw
    system.update(storage, bb);

    CHECK(storage.has_component<Position>(e) == false);
}
