/**
 * Unit tests for AnimationStateSystem.
 *
 * Verifies state change detection, Animation parameter updates from
 * Blackboard definitions, graceful handling of missing components/definitions,
 * and state synchronization.
 *
 * Testing Framework: Catch2
 * Requirements tested: 6.1, 6.2, 6.3, 7.1, 7.2, 7.3, 7.4, 8.1, 8.2,
 *                      14.1, 14.2, 14.3, 14.4, 14.5
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/animation_state_system.hpp"

/// Helper: set up one animation definition in the Blackboard
static void setup_anim_def(Blackboard& bb,
                           const std::string& gem_id,
                           const std::string& state,
                           int start_frame,
                           int frame_count,
                           float frame_duration,
                           bool looping) {
    std::string prefix = "anim_def." + gem_id + "." + state;
    bb.set<int>(prefix + ".start_frame", start_frame);
    bb.set<int>(prefix + ".frame_count", frame_count);
    bb.set<float>(prefix + ".frame_duration", frame_duration);
    bb.set<bool>(prefix + ".looping", looping);
}

/// Helper: set up gem_red definitions for all 4 states
static void setup_red_definitions(Blackboard& bb) {
    setup_anim_def(bb, "gem_red", "idle",        0, 1, 0.0f,  false);
    setup_anim_def(bb, "gem_red", "highlighted",  1, 2, 0.3f,  true);
    setup_anim_def(bb, "gem_red", "destroying",   3, 4, 0.12f, false);
    setup_anim_def(bb, "gem_red", "spawning",     7, 1, 0.0f,  false);
}

TEST_CASE("AnimationStateSystem: StateChangeUpdatesAnimation",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    setup_red_definitions(bb);

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"highlighted", "idle", false});
    storage.add_component<Animation>(e, Animation{});
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});

    system.update(storage, bb);

    auto anim = storage.get_component<Animation>(e);
    REQUIRE(anim.has_value());
    CHECK(anim->get().start_frame == 1);
    CHECK(anim->get().frame_count == 2);
    CHECK_THAT(anim->get().frame_duration,
               Catch::Matchers::WithinAbs(0.3f, 0.001f));
    CHECK(anim->get().looping == true);
    CHECK_THAT(anim->get().elapsed,
               Catch::Matchers::WithinAbs(0.0f, 0.001f));
    CHECK(anim->get().playing == true);
    CHECK(anim->get().finished == false);
    CHECK(anim->get().current_frame == 1);
}

TEST_CASE("AnimationStateSystem: NoStateChangeNoUpdate",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"idle", "idle", false});
    Animation anim_init;
    anim_init.start_frame = 99;
    anim_init.frame_count = 99;
    storage.add_component<Animation>(e, anim_init);

    system.update(storage, bb);

    auto anim = storage.get_component<Animation>(e);
    REQUIRE(anim.has_value());
    CHECK(anim->get().start_frame == 99);
    CHECK(anim->get().frame_count == 99);
}

TEST_CASE("AnimationStateSystem: NoBlockTypeNoUpdate",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    setup_red_definitions(bb);

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"highlighted", "idle", false});
    Animation anim_init;
    anim_init.start_frame = 99;
    storage.add_component<Animation>(e, anim_init);
    // No BlockType added

    system.update(storage, bb);

    auto anim = storage.get_component<Animation>(e);
    REQUIRE(anim.has_value());
    CHECK(anim->get().start_frame == 99);
}

TEST_CASE("AnimationStateSystem: MissingDefinitionNoUpdate",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    setup_red_definitions(bb);

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"nonexistent", "idle", false});
    Animation anim_init;
    anim_init.start_frame = 99;
    storage.add_component<Animation>(e, anim_init);
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});

    system.update(storage, bb);

    auto anim = storage.get_component<Animation>(e);
    REQUIRE(anim.has_value());
    CHECK(anim->get().start_frame == 99);
}

TEST_CASE("AnimationStateSystem: StateSyncAfterChange",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    setup_red_definitions(bb);

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"highlighted", "idle", false});
    storage.add_component<Animation>(e, Animation{});
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});

    system.update(storage, bb);

    auto as = storage.get_component<AnimationState>(e);
    REQUIRE(as.has_value());
    CHECK(as->get().previous_state == "highlighted");
    CHECK(as->get().state_changed == true);
}

TEST_CASE("AnimationStateSystem: StateSyncNoChange",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"idle", "idle", false});
    storage.add_component<Animation>(e, Animation{});

    system.update(storage, bb);

    auto as = storage.get_component<AnimationState>(e);
    REQUIRE(as.has_value());
    CHECK(as->get().previous_state == "idle");
    CHECK(as->get().state_changed == false);
}

TEST_CASE("AnimationStateSystem: AnimationResetOnChange",
          "[animation_state_system]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;

    setup_red_definitions(bb);

    Entity e = em.create_entity();
    storage.add_component<AnimationState>(e,
        AnimationState{"destroying", "idle", false});
    Animation anim_init;
    anim_init.elapsed = 5.0f;
    anim_init.playing = false;
    anim_init.finished = true;
    anim_init.current_frame = 99;
    storage.add_component<Animation>(e, anim_init);
    storage.add_component<BlockType>(e, BlockType{"red", 0, false});

    system.update(storage, bb);

    auto anim = storage.get_component<Animation>(e);
    REQUIRE(anim.has_value());
    CHECK_THAT(anim->get().elapsed,
               Catch::Matchers::WithinAbs(0.0f, 0.001f));
    CHECK(anim->get().playing == true);
    CHECK(anim->get().finished == false);
    CHECK(anim->get().current_frame == 3);  // destroying start_frame
}
