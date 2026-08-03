/**
 * Property-based tests for AnimationStateSystem.
 *
 * These tests verify universal properties for the animation state system:
 * definition matching on state change, no-change idempotence, and state
 * synchronization invariant.
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 6.2, 7.1, 7.2, 7.3, 8.1, 15.4, 16.1, 17.1
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include <catch2/catch_approx.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/animation_state_system.hpp"
#include <random>
#include <vector>
#include <string>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

static const std::vector<std::string> GEM_COLORS = {
    "red", "blue", "green", "yellow", "purple", "orange"
};

static const std::vector<std::string> STATES = {
    "idle", "highlighted", "destroying", "spawning"
};

/// Helper: set up all animation definitions for all 6 colors × 4 states
static void setup_all_definitions(Blackboard& bb) {
    // Frame layout: each color occupies one row of 8 frames
    // idle=offset 0, highlighted=offset 1, destroying=offset 3, spawning=offset 7
    struct StateDef {
        std::string name;
        int offset;
        int frame_count;
        float frame_duration;
        bool looping;
    };
    std::vector<StateDef> state_defs = {
        {"idle",        0, 1, 0.0f,  false},
        {"highlighted", 1, 2, 0.3f,  true},
        {"destroying",  3, 4, 0.12f, false},
        {"spawning",    7, 1, 0.0f,  false}
    };

    for (int ci = 0; ci < static_cast<int>(GEM_COLORS.size()); ++ci) {
        for (const auto& sd : state_defs) {
            std::string prefix = "anim_def.gem_" + GEM_COLORS[ci] + "." + sd.name;
            bb.set<int>(prefix + ".start_frame", ci * 8 + sd.offset);
            bb.set<int>(prefix + ".frame_count", sd.frame_count);
            bb.set<float>(prefix + ".frame_duration", sd.frame_duration);
            bb.set<bool>(prefix + ".looping", sd.looping);
        }
    }
}

/// Helper: read a definition from the Blackboard
struct AnimDef {
    int start_frame;
    int frame_count;
    float frame_duration;
    bool looping;
};

static AnimDef get_definition(const Blackboard& bb,
                              const std::string& color,
                              const std::string& state) {
    std::string prefix = "anim_def.gem_" + color + "." + state;
    return AnimDef{
        bb.get<int>(prefix + ".start_frame"),
        bb.get<int>(prefix + ".frame_count"),
        bb.get<float>(prefix + ".frame_duration"),
        bb.get<bool>(prefix + ".looping")
    };
}

// ============================================================================
// Property 1: State change updates Animation to match definition
// Feature: 080-10-lua-animation-triggers, Property 1: State change matches definition
//
// **Validates: Requirements 7.1, 7.2, 7.3, 15.4**
//
// For any randomly generated entity with AnimationState, BlockType, and
// Animation, where current_state differs from previous_state and a matching
// animation definition exists, after running AnimationStateSystem update,
// Animation parameters shall match the Blackboard definition.
// ============================================================================
TEST_CASE("Property: state change matches definition", "[animation_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(GEM_COLORS.size()) - 1);
    std::uniform_int_distribution<int> state_dist(0, static_cast<int>(STATES.size()) - 1);
    std::uniform_int_distribution<int> frame_dist(0, 100);
    std::uniform_real_distribution<float> float_dist(0.0f, 10.0f);
    std::uniform_int_distribution<int> bool_dist(0, 1);

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;
    setup_all_definitions(bb);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int ci = color_dist(gen);
        std::string color = GEM_COLORS[ci];
        int target_idx = state_dist(gen);
        std::string target_state = STATES[target_idx];

        // Pick a different previous state
        int prev_idx = (target_idx + 1 + state_dist(gen)) % static_cast<int>(STATES.size());
        if (prev_idx == target_idx) prev_idx = (target_idx + 1) % static_cast<int>(STATES.size());
        std::string prev_state = STATES[prev_idx];

        Entity e = em.create_entity();
        storage.add_component<AnimationState>(e,
            AnimationState{target_state, prev_state, false});

        // Random initial Animation values
        Animation anim_init;
        anim_init.start_frame = frame_dist(gen);
        anim_init.frame_count = frame_dist(gen);
        anim_init.frame_duration = float_dist(gen);
        anim_init.looping = static_cast<bool>(bool_dist(gen));
        anim_init.elapsed = float_dist(gen);
        anim_init.playing = static_cast<bool>(bool_dist(gen));
        anim_init.finished = static_cast<bool>(bool_dist(gen));
        anim_init.current_frame = frame_dist(gen);
        storage.add_component<Animation>(e, anim_init);

        storage.add_component<BlockType>(e, BlockType{color, ci, false});

        system.update(storage, bb);

        auto def = get_definition(bb, color, target_state);
        auto anim = storage.get_component<Animation>(e);
        REQUIRE(anim.has_value());

        REQUIRE(anim->get().start_frame == def.start_frame);
        REQUIRE(anim->get().frame_count == def.frame_count);
        REQUIRE(anim->get().frame_duration == Catch::Approx(def.frame_duration));
        REQUIRE(anim->get().looping == def.looping);
        REQUIRE(anim->get().elapsed == Catch::Approx(0.0f));
        REQUIRE(anim->get().playing);
        REQUIRE_FALSE(anim->get().finished);
        REQUIRE(anim->get().current_frame == def.start_frame);
    }
}

// ============================================================================
// Property 2: No state change means Animation unchanged
// Feature: 080-10-lua-animation-triggers, Property 2: No-change idempotence
//
// **Validates: Requirements 6.2, 16.1**
//
// For any randomly generated entity with AnimationState where current_state
// equals previous_state, after running AnimationStateSystem update, all
// Animation fields shall be identical to their values before the update.
// ============================================================================
TEST_CASE("Property: no change idempotence", "[animation_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(GEM_COLORS.size()) - 1);
    std::uniform_int_distribution<int> state_dist(0, static_cast<int>(STATES.size()) - 1);
    std::uniform_int_distribution<int> frame_dist(0, 100);
    std::uniform_real_distribution<float> float_dist(0.0f, 10.0f);
    std::uniform_int_distribution<int> bool_dist(0, 1);

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;
    setup_all_definitions(bb);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int ci = color_dist(gen);
        std::string color = GEM_COLORS[ci];
        std::string state = STATES[state_dist(gen)];

        Entity e = em.create_entity();
        // Same current and previous state — no change
        storage.add_component<AnimationState>(e,
            AnimationState{state, state, false});

        // Random Animation values
        Animation anim_init;
        anim_init.start_frame = frame_dist(gen);
        anim_init.frame_count = frame_dist(gen);
        anim_init.frame_duration = float_dist(gen);
        anim_init.looping = static_cast<bool>(bool_dist(gen));
        anim_init.elapsed = float_dist(gen);
        anim_init.playing = static_cast<bool>(bool_dist(gen));
        anim_init.finished = static_cast<bool>(bool_dist(gen));
        anim_init.current_frame = frame_dist(gen);
        storage.add_component<Animation>(e, anim_init);

        storage.add_component<BlockType>(e, BlockType{color, ci, false});

        // Record values before update
        int before_start = anim_init.start_frame;
        int before_count = anim_init.frame_count;
        float before_duration = anim_init.frame_duration;
        bool before_looping = anim_init.looping;
        float before_elapsed = anim_init.elapsed;
        bool before_playing = anim_init.playing;
        bool before_finished = anim_init.finished;
        int before_current = anim_init.current_frame;

        system.update(storage, bb);

        auto anim = storage.get_component<Animation>(e);
        REQUIRE(anim.has_value());
        REQUIRE(anim->get().start_frame == before_start);
        REQUIRE(anim->get().frame_count == before_count);
        REQUIRE(anim->get().frame_duration == Catch::Approx(before_duration));
        REQUIRE(anim->get().looping == before_looping);
        REQUIRE(anim->get().elapsed == Catch::Approx(before_elapsed));
        REQUIRE(anim->get().playing == before_playing);
        REQUIRE(anim->get().finished == before_finished);
        REQUIRE(anim->get().current_frame == before_current);
    }
}

// ============================================================================
// Property 3: State synchronization invariant
// Feature: 080-10-lua-animation-triggers, Property 3: State synchronization
//
// **Validates: Requirements 8.1, 17.1**
//
// For any entity with AnimationState after running AnimationStateSystem
// update, AnimationState.previous_state shall equal AnimationState.current_state.
// If a state change occurred, state_changed shall be true; otherwise false.
// ============================================================================
TEST_CASE("Property: state synchronization", "[animation_state]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(GEM_COLORS.size()) - 1);
    std::uniform_int_distribution<int> state_dist(0, static_cast<int>(STATES.size()) - 1);

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    AnimationStateSystem system;
    setup_all_definitions(bb);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int ci = color_dist(gen);
        std::string color = GEM_COLORS[ci];
        std::string current = STATES[state_dist(gen)];
        std::string previous = STATES[state_dist(gen)];
        bool was_different = (current != previous);

        Entity e = em.create_entity();
        storage.add_component<AnimationState>(e,
            AnimationState{current, previous, false});
        storage.add_component<Animation>(e, Animation{});
        storage.add_component<BlockType>(e, BlockType{color, ci, false});

        system.update(storage, bb);

        auto as = storage.get_component<AnimationState>(e);
        REQUIRE(as.has_value());
        REQUIRE(as->get().previous_state == as->get().current_state);

        if (was_different) {
            REQUIRE(as->get().state_changed);
        } else {
            REQUIRE_FALSE(as->get().state_changed);
        }
    }
}
