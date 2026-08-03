/**
 * Integration tests for the Lua gem-highlight controller.
 *
 * These tests drive the *actual* assets/scripts/gem_highlight.lua through the
 * engine's ScriptSystem. The script puts each gem into the "matched" or "drift"
 * AnimationState based on the Matched tag; the AnimationStateSystem then applies
 * that state's animation_definitions entry to the gem's Animation. The tests run
 * both systems and assert the resulting state + Animation. The Lua script is the
 * shipped implementation — there is no parallel C++ system.
 *
 * The script file is loaded from CLASS_ROOT_DIR/assets/scripts/gem_highlight.lua
 * (CLASS_ROOT_DIR is injected by CMake), exactly as the running game loads it.
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "engine/lua_manager.hpp"
#include "engine/ecs/systems/script_system.hpp"
#include "game/animation_state_system.hpp"

#include <cmath>
#include <string>

// idle = static pose; drift = slow unmatched rotation; matched = fast wiggle.
static constexpr float MATCHED_FD = 0.03f;

/// Seed anim_def.gem_<color>.{idle,drift,matched}.* for one color (atlas row = index*8).
static void set_color_defs(Blackboard& bb, const std::string& color, int index) {
    int row = index * 8;
    for (const char* state : {"idle", "drift", "matched"}) {
        std::string p = "anim_def.gem_" + color + "." + state;
        bb.set<int>(p + ".start_frame", row);
        bb.set<int>(p + ".frame_count", 8);
        if (std::string(state) == "matched") {
            bb.set<float>(p + ".frame_duration", MATCHED_FD);
        } else if (std::string(state) == "drift") {
            bb.set<float>(p + ".frame_duration", 0.25f);
        } else {
            bb.set<float>(p + ".frame_duration", 0.0f);
        }
        bb.set<bool>(p + ".looping", true);
    }
}

/// Create a gem with Animation + AnimationState("idle") + BlockType, like BlockSpawnSystem.
static Entity create_gem(EntityManager& em, ComponentStorage& storage,
                         const std::string& color, int index) {
    Entity e = em.create_entity();
    int row = index * 8;
    storage.add_component<Animation>(e, Animation{
        row, row, 8, 0.0f, 0.0f, true, false, false
    });
    storage.add_component<AnimationState>(e, AnimationState{"idle", "", false});
    storage.add_component<BlockType>(e, BlockType{color, index, false});
    return e;
}

/// Create the scripted controller entity that runs gem_highlight.lua.
static Entity create_controller(EntityManager& em, ComponentStorage& storage) {
    Entity c = em.create_entity();
    storage.add_component<Script>(c, Script{"scripts/gem_highlight.lua", false});
    return c;
}

// -----------------------------------------------------------------------
// Matched gem -> "matched" state -> fast wiggle applied by AnimationStateSystem
// -----------------------------------------------------------------------
TEST_CASE("GemHighlightLua: matched gem enters matched state", "[gem_highlight][lua]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    set_color_defs(bb, "red", 0);

    Entity gem = create_gem(em, storage, "red", 0);
    storage.add_component<Matched>(gem, Matched{});
    create_controller(em, storage);

    LuaManager lua_manager;
    ScriptSystem script_system(lua_manager);
    AnimationStateSystem anim_state;

    script_system.update(storage, em, bb);   // lua: current_state = "matched"
    anim_state.update(storage, bb);           // applies the matched definition

    CHECK(storage.get_component<AnimationState>(gem)->get().current_state == "matched");
    auto a = storage.get_component<Animation>(gem);
    REQUIRE(a.has_value());
    CHECK(a->get().playing == true);
    CHECK(std::fabs(a->get().frame_duration - MATCHED_FD) < 1e-6f);
}

// -----------------------------------------------------------------------
// Unmatched gem -> "drift" state -> slow rotation
// -----------------------------------------------------------------------
TEST_CASE("GemHighlightLua: unmatched gem enters drift", "[gem_highlight][lua]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    set_color_defs(bb, "blue", 1);

    Entity gem = create_gem(em, storage, "blue", 1);
    // Pretend it had been matched, so we observe the transition back to drift.
    auto& as = storage.get_component<AnimationState>(gem)->get();
    as.current_state = "matched";
    as.previous_state = "matched";
    create_controller(em, storage);

    LuaManager lua_manager;
    ScriptSystem script_system(lua_manager);
    AnimationStateSystem anim_state;

    script_system.update(storage, em, bb);   // lua: current_state = "drift"
    anim_state.update(storage, bb);           // applies the drift definition

    CHECK(storage.get_component<AnimationState>(gem)->get().current_state == "drift");
    auto a = storage.get_component<Animation>(gem);
    REQUIRE(a.has_value());
    CHECK(std::fabs(a->get().frame_duration - 0.25f) < 1e-6f);  // slow drift
    CHECK(a->get().current_frame == 8);                         // reset to drift start_frame
}

// -----------------------------------------------------------------------
// Mixed board: matched and unmatched gems resolved in one update
// -----------------------------------------------------------------------
TEST_CASE("GemHighlightLua: mixed board", "[gem_highlight][lua]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    set_color_defs(bb, "red", 0);
    set_color_defs(bb, "green", 2);

    Entity matched   = create_gem(em, storage, "red", 0);
    Entity unmatched = create_gem(em, storage, "green", 2);
    storage.add_component<Matched>(matched, Matched{});
    create_controller(em, storage);

    LuaManager lua_manager;
    ScriptSystem script_system(lua_manager);
    AnimationStateSystem anim_state;
    script_system.update(storage, em, bb);
    anim_state.update(storage, bb);

    CHECK(storage.get_component<AnimationState>(matched)->get().current_state == "matched");
    CHECK(storage.get_component<AnimationState>(unmatched)->get().current_state == "drift");
    CHECK(std::fabs(storage.get_component<Animation>(matched)->get().frame_duration - MATCHED_FD) < 1e-6f);
    CHECK(std::fabs(storage.get_component<Animation>(unmatched)->get().frame_duration - 0.25f) < 1e-6f);
}