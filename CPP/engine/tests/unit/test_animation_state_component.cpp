/**
 * Unit tests for AnimationState component storage and destruction pipeline.
 *
 * Verifies that AnimationState can be added, retrieved, removed, and queried
 * via ComponentStorage, and that the destruction pipeline cleans it up.
 *
 * Testing Framework: Catch2
 * Requirements tested: 1.1, 1.2, 1.3, 2.1, 3.1, 12.1, 12.2, 12.3
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/destruction.hpp"

TEST_CASE("AnimationState: DefaultValues", "[animation_state][component]") {
    AnimationState as;
    REQUIRE(as.current_state == "idle");
    REQUIRE(as.previous_state == "");
    REQUIRE(as.state_changed == false);
}

TEST_CASE("AnimationState: AddAndRetrieve", "[animation_state][component]") {
    EntityManager em;
    ComponentStorage storage;
    Entity e = em.create_entity();

    AnimationState as;
    as.current_state = "highlighted";
    as.previous_state = "idle";
    as.state_changed = true;
    storage.add_component<AnimationState>(e, as);

    auto retrieved = storage.get_component<AnimationState>(e);
    REQUIRE(retrieved.has_value());
    REQUIRE(retrieved->get().current_state == "highlighted");
    REQUIRE(retrieved->get().previous_state == "idle");
    REQUIRE(retrieved->get().state_changed == true);
}

TEST_CASE("AnimationState: RemoveComponent", "[animation_state][component]") {
    EntityManager em;
    ComponentStorage storage;
    Entity e = em.create_entity();

    storage.add_component<AnimationState>(e, AnimationState{});
    REQUIRE(storage.has_component<AnimationState>(e));

    storage.remove_component<AnimationState>(e);
    REQUIRE_FALSE(storage.has_component<AnimationState>(e));
}

TEST_CASE("AnimationState: EntitiesWithComponent", "[animation_state][component]") {
    EntityManager em;
    ComponentStorage storage;

    Entity e1 = em.create_entity();
    Entity e2 = em.create_entity();
    Entity e3 = em.create_entity();

    storage.add_component<AnimationState>(e1, AnimationState{});
    storage.add_component<AnimationState>(e2, AnimationState{});
    storage.add_component<AnimationState>(e3, AnimationState{});

    auto entities = storage.entities_with_component<AnimationState>();
    REQUIRE(entities.size() == 3);
}

TEST_CASE("AnimationState: DestructionPipeline", "[animation_state][component][destruction]") {
    EntityManager em;
    ComponentStorage storage;
    Entity e = em.create_entity();

    storage.add_component<AnimationState>(e, AnimationState{});
    storage.add_component<DestroyRequest>(e, DestroyRequest{});

    REQUIRE(storage.has_component<AnimationState>(e));

    destroy_marked_entities(em, storage);

    REQUIRE_FALSE(storage.has_component<AnimationState>(e));
    REQUIRE_FALSE(em.is_alive(e));
}
