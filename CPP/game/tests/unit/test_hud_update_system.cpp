/**
 * Unit tests for HudUpdateSystem.
 *
 * Verifies that the system correctly reads game state from the Blackboard
 * and formats HUD text content for score, moves, level name, and game state.
 *
 * Requirements tested: 10.1, 10.2, 10.3, 10.4, 10.5, 10.6, 10.7, 10.8
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/hud_update_system.hpp"

/// Helper: create a HUD entity with Text and ScreenPosition, register on Blackboard
static Entity create_hud_entity(EntityManager& em, ComponentStorage& storage,
                                Blackboard& bb, const std::string& id) {
    Entity e = em.create_entity();
    storage.add_component<Text>(e, Text{"", "default.ttf", 20.0f, {255, 255, 255, 255}});
    storage.add_component<ScreenPosition>(e, ScreenPosition{0.0f, 0.0f});
    bb.set<Entity>("entity.id." + id, e);
    return e;
}

TEST_CASE("HudUpdateSystem — score display", "[hud_update][unit]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    HudUpdateSystem system;

    Entity score_entity = create_hud_entity(em, storage, bb, "hud_score");

    SECTION("Score 0 → \"Score: 0\"") {
        bb.set<int>("game.score", 0);
        system.update(storage, bb);
        auto text = storage.get_component<Text>(score_entity);
        REQUIRE(text->get().content == "Score: 0");
    }

    SECTION("Score 2400 → \"Score: 2400\"") {
        bb.set<int>("game.score", 2400);
        system.update(storage, bb);
        auto text = storage.get_component<Text>(score_entity);
        REQUIRE(text->get().content == "Score: 2400");
    }
}

TEST_CASE("HudUpdateSystem — moves display", "[hud_update][unit]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    HudUpdateSystem system;

    Entity moves_entity = create_hud_entity(em, storage, bb, "hud_moves");

    SECTION("Moves 20 → \"Moves: 20\"") {
        bb.set<int>("game.moves_remaining", 20);
        system.update(storage, bb);
        auto text = storage.get_component<Text>(moves_entity);
        REQUIRE(text->get().content == "Moves: 20");
    }

    SECTION("Moves 0 → \"Moves: 0\"") {
        bb.set<int>("game.moves_remaining", 0);
        system.update(storage, bb);
        auto text = storage.get_component<Text>(moves_entity);
        REQUIRE(text->get().content == "Moves: 0");
    }
}

TEST_CASE("HudUpdateSystem — level name display", "[hud_update][unit]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    HudUpdateSystem system;

    Entity level_entity = create_hud_entity(em, storage, bb, "hud_level_name");

    SECTION("Level 1 + name → \"Level 1: Getting Started\"") {
        bb.set<int>("game.level", 1);
        bb.set<std::string>("levels.1.name", std::string("Getting Started"));
        system.update(storage, bb);
        auto text = storage.get_component<Text>(level_entity);
        REQUIRE(text->get().content == "Level 1: Getting Started");
    }

    SECTION("Level 2 without name → \"Level 2\"") {
        bb.set<int>("game.level", 2);
        system.update(storage, bb);
        auto text = storage.get_component<Text>(level_entity);
        REQUIRE(text->get().content == "Level 2");
    }
}

TEST_CASE("HudUpdateSystem — game state overlay", "[hud_update][unit]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    HudUpdateSystem system;

    Entity state_entity = create_hud_entity(em, storage, bb, "hud_game_state");

    SECTION("level_complete → \"LEVEL COMPLETE!\"") {
        bb.set<std::string>("game.state", std::string("level_complete"));
        system.update(storage, bb);
        auto text = storage.get_component<Text>(state_entity);
        REQUIRE(text->get().content == "LEVEL COMPLETE!");
    }

    SECTION("game_over → \"GAME OVER\"") {
        bb.set<std::string>("game.state", std::string("game_over"));
        system.update(storage, bb);
        auto text = storage.get_component<Text>(state_entity);
        REQUIRE(text->get().content == "GAME OVER");
    }

    SECTION("playing → empty string") {
        bb.set<std::string>("game.state", std::string("playing"));
        system.update(storage, bb);
        auto text = storage.get_component<Text>(state_entity);
        REQUIRE(text->get().content == "");
    }
}

TEST_CASE("HudUpdateSystem — missing entity keys are silently skipped", "[hud_update][unit]") {
    ComponentStorage storage;
    Blackboard bb;
    HudUpdateSystem system;

    // No entity IDs on blackboard — should not crash
    REQUIRE_NOTHROW(system.update(storage, bb));
}
