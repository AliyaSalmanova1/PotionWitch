/**
 * Unit tests for GameStateSystem
 *
 * These tests verify level initialization, move detection, objective tracking,
 * state transitions, and terminal state behavior.
 *
 * Requirements tested: 11.1, 11.2, 12.1, 12.2, 13.1, 13.2, 13.3,
 *                      14.1, 14.2, 14.3, 15.1, 15.2, 15.3, 15.4, 15.5
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "engine/gamedata_loader.hpp"
#include "game/game_state_system.hpp"
#include <fstream>
#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>

/// Helper: set up level config in Blackboard for level 1
static void setup_level_config(Blackboard& bb) {
    bb.set<std::string>("levels.1.name", "Getting Started");
    bb.set<int>("levels.1.moves", 20);
    bb.set<int>("levels.1.objective_count", 2);
    bb.set<std::string>("levels.1.objective.0.type", "red");
    bb.set<int>("levels.1.objective.0.target", 10);
    bb.set<std::string>("levels.1.objective.1.type", "blue");
    bb.set<int>("levels.1.objective.1.target", 10);
}

/// Helper: create an entity with DestroyRequest and BlockType
static Entity create_destroyed_gem(EntityManager& em, ComponentStorage& storage,
                                   const std::string& color) {
    Entity e = em.create_entity();
    storage.add_component<DestroyRequest>(e, DestroyRequest{});
    storage.add_component<BlockType>(e, BlockType{color, 0, false});
    return e;
}

// -----------------------------------------------------------------------
// 5.1 LevelsLoaderWithSection: JSON with levels → Blackboard keys populated
// Validates: Requirement 11.1
// -----------------------------------------------------------------------
TEST_CASE("GameState: LevelsLoaderWithSection", "[game_state]") {
    std::string tmp_path = "test_levels_loader_with.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "width": 640, "height": 640 },
            "levels": {
                "1": {
                    "name": "Getting Started",
                    "moves": 20,
                    "objectives": [
                        {"type": "red", "target": 10},
                        {"type": "blue", "target": 10}
                    ]
                }
            }
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    load_game_data(tmp_path, em, storage, bb);

    CHECK(bb.get<std::string>("levels.1.name") == "Getting Started");
    CHECK(bb.get<int>("levels.1.moves") == 20);
    CHECK(bb.get<int>("levels.1.objective_count") == 2);
    CHECK(bb.get<std::string>("levels.1.objective.0.type") == "red");
    CHECK(bb.get<int>("levels.1.objective.0.target") == 10);
    CHECK(bb.get<std::string>("levels.1.objective.1.type") == "blue");
    CHECK(bb.get<int>("levels.1.objective.1.target") == 10);

    std::remove(tmp_path.c_str());
}

// -----------------------------------------------------------------------
// 5.2 LevelsLoaderWithoutSection: JSON without levels → no error, no keys
// Validates: Requirement 11.2
// -----------------------------------------------------------------------
TEST_CASE("GameState: LevelsLoaderWithoutSection", "[game_state]") {
    std::string tmp_path = "test_levels_loader_without.json";
    {
        std::ofstream out(tmp_path);
        out << R"({
            "window": { "width": 640, "height": 640 }
        })";
    }

    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;

    load_game_data(tmp_path, em, storage, bb);

    CHECK_FALSE(bb.has("levels.1.name"));

    std::remove(tmp_path.c_str());
}

// -----------------------------------------------------------------------
// 5.3 InitLevel_SetsAllKeys: init_level(1) → all game state keys set
// Validates: Requirement 12.1
// -----------------------------------------------------------------------
TEST_CASE("GameState: InitLevel_SetsAllKeys", "[game_state]") {
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    CHECK(bb.get<int>("game.level") == 1);
    CHECK(bb.get<int>("game.moves_remaining") == 20);
    CHECK(bb.get<std::string>("game.state") == "playing");
    CHECK(bb.get<int>("game.objective.red.target") == 10);
    CHECK(bb.get<int>("game.objective.red.collected") == 0);
    CHECK(bb.get<int>("game.objective.blue.target") == 10);
    CHECK(bb.get<int>("game.objective.blue.collected") == 0);
}

// -----------------------------------------------------------------------
// 5.4 InitLevel_ObjectiveColors: init_level → objective_colors correct
// Validates: Requirement 12.2
// -----------------------------------------------------------------------
TEST_CASE("GameState: InitLevel_ObjectiveColors", "[game_state]") {
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    auto colors = bb.get<std::vector<std::string>>("game.objective_colors");
    CHECK(colors.size() == 2);
    CHECK(std::find(colors.begin(), colors.end(), "red") != colors.end());
    CHECK(std::find(colors.begin(), colors.end(), "blue") != colors.end());
}

// -----------------------------------------------------------------------
// 5.5 MoveDetected_MovesDecrement: destroyed gems → moves_remaining -= 1
// Validates: Requirement 13.1
// -----------------------------------------------------------------------
TEST_CASE("GameState: MoveDetected_MovesDecrement", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");

    system.update(storage, bb);

    CHECK(bb.get<int>("game.moves_remaining") == 19);
}

// -----------------------------------------------------------------------
// 5.6 NoDestruction_NoMoveCount: no destroyed gems → moves unchanged
// Validates: Requirement 13.2
// -----------------------------------------------------------------------
TEST_CASE("GameState: NoDestruction_NoMoveCount", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // No entities with DestroyRequest + BlockType
    system.update(storage, bb);

    CHECK(bb.get<int>("game.moves_remaining") == 20);
}

// -----------------------------------------------------------------------
// 5.7 MultipleDestroyed_SingleMove: 7 destroyed → moves -= 1, not 7
// Validates: Requirement 13.3
// -----------------------------------------------------------------------
TEST_CASE("GameState: MultipleDestroyed_SingleMove", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "blue");
    create_destroyed_gem(em, storage, "blue");
    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "yellow");

    system.update(storage, bb);

    CHECK(bb.get<int>("game.moves_remaining") == 19);
}

// -----------------------------------------------------------------------
// 5.8 ObjectiveTracking_RedGems: 3 red destroyed → target=7, collected=3
// Validates: Requirement 14.1
// -----------------------------------------------------------------------
TEST_CASE("GameState: ObjectiveTracking_RedGems", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");

    system.update(storage, bb);

    CHECK(bb.get<int>("game.objective.red.target") == 7);
    CHECK(bb.get<int>("game.objective.red.collected") == 3);
    CHECK(bb.get<int>("game.objective.blue.target") == 10);
    CHECK(bb.get<int>("game.objective.blue.collected") == 0);
}

// -----------------------------------------------------------------------
// 5.9 ObjectiveTracking_NonObjectiveColor: green destroyed → no change
// Validates: Requirement 14.2
// -----------------------------------------------------------------------
TEST_CASE("GameState: ObjectiveTracking_NonObjectiveColor", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "green");
    create_destroyed_gem(em, storage, "green");

    system.update(storage, bb);

    CHECK(bb.get<int>("game.objective.red.target") == 10);
    CHECK(bb.get<int>("game.objective.blue.target") == 10);
    CHECK(bb.get<int>("game.moves_remaining") == 19);
}

// -----------------------------------------------------------------------
// 5.10 ObjectiveTracking_ExceedsTarget: 15 red → target=0, collected=15
// Validates: Requirement 14.3
// -----------------------------------------------------------------------
TEST_CASE("GameState: ObjectiveTracking_ExceedsTarget", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    for (int i = 0; i < 15; ++i) {
        create_destroyed_gem(em, storage, "red");
    }

    system.update(storage, bb);

    CHECK(bb.get<int>("game.objective.red.target") == 0);
    CHECK(bb.get<int>("game.objective.red.collected") == 15);
}

// -----------------------------------------------------------------------
// 5.11 StateTransition_LevelComplete: all objectives met → level_complete
// Validates: Requirement 15.1
// -----------------------------------------------------------------------
TEST_CASE("GameState: StateTransition_LevelComplete", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // Manually set objectives near completion
    bb.set<int>("game.objective.red.target", 1);
    bb.set<int>("game.objective.blue.target", 0);

    create_destroyed_gem(em, storage, "red");

    system.update(storage, bb);

    CHECK(bb.get<std::string>("game.state") == "level_complete");
}

// -----------------------------------------------------------------------
// 5.12 StateTransition_GameOver: moves exhausted, objectives not met
// Validates: Requirement 15.2
// -----------------------------------------------------------------------
TEST_CASE("GameState: StateTransition_GameOver", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // Set moves to 1, objectives still high
    bb.set<int>("game.moves_remaining", 1);
    bb.set<int>("game.objective.red.target", 5);

    // Destroy a non-objective color so objectives aren't met
    create_destroyed_gem(em, storage, "green");

    system.update(storage, bb);

    CHECK(bb.get<std::string>("game.state") == "game_over");
}

// -----------------------------------------------------------------------
// 5.13 StateTransition_LastMoveCompletes: last move + all met → level_complete
// Validates: Requirement 15.3
// -----------------------------------------------------------------------
TEST_CASE("GameState: StateTransition_LastMoveCompletes", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // Last move, and objectives will be met
    bb.set<int>("game.moves_remaining", 1);
    bb.set<int>("game.objective.red.target", 2);
    bb.set<int>("game.objective.blue.target", 0);

    create_destroyed_gem(em, storage, "red");
    create_destroyed_gem(em, storage, "red");

    system.update(storage, bb);

    CHECK(bb.get<std::string>("game.state") == "level_complete");
}

// -----------------------------------------------------------------------
// 5.14 TerminalState_LevelComplete_NoProcessing: no changes after win
// Validates: Requirement 15.4
// -----------------------------------------------------------------------
TEST_CASE("GameState: TerminalState_LevelComplete_NoProcessing", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // Set terminal state
    bb.set<std::string>("game.state", "level_complete");

    int moves_before = bb.get<int>("game.moves_remaining");
    int red_target_before = bb.get<int>("game.objective.red.target");
    int red_collected_before = bb.get<int>("game.objective.red.collected");
    int blue_target_before = bb.get<int>("game.objective.blue.target");
    int blue_collected_before = bb.get<int>("game.objective.blue.collected");

    // Create destroyed gems
    for (int i = 0; i < 5; ++i) {
        create_destroyed_gem(em, storage, "red");
    }

    system.update(storage, bb);

    CHECK(bb.get<int>("game.moves_remaining") == moves_before);
    CHECK(bb.get<int>("game.objective.red.target") == red_target_before);
    CHECK(bb.get<int>("game.objective.red.collected") == red_collected_before);
    CHECK(bb.get<int>("game.objective.blue.target") == blue_target_before);
    CHECK(bb.get<int>("game.objective.blue.collected") == blue_collected_before);
}

// -----------------------------------------------------------------------
// 5.15 TerminalState_GameOver_NoProcessing: no changes after loss
// Validates: Requirement 15.5
// -----------------------------------------------------------------------
TEST_CASE("GameState: TerminalState_GameOver_NoProcessing", "[game_state]") {
    EntityManager em;
    ComponentStorage storage;
    Blackboard bb;
    setup_level_config(bb);

    GameStateSystem system;
    system.init_level(1, bb);

    // Set terminal state
    bb.set<std::string>("game.state", "game_over");

    int moves_before = bb.get<int>("game.moves_remaining");
    int red_target_before = bb.get<int>("game.objective.red.target");
    int red_collected_before = bb.get<int>("game.objective.red.collected");
    int blue_target_before = bb.get<int>("game.objective.blue.target");
    int blue_collected_before = bb.get<int>("game.objective.blue.collected");

    // Create destroyed gems
    for (int i = 0; i < 5; ++i) {
        create_destroyed_gem(em, storage, "red");
    }

    system.update(storage, bb);

    CHECK(bb.get<int>("game.moves_remaining") == moves_before);
    CHECK(bb.get<int>("game.objective.red.target") == red_target_before);
    CHECK(bb.get<int>("game.objective.red.collected") == red_collected_before);
    CHECK(bb.get<int>("game.objective.blue.target") == blue_target_before);
    CHECK(bb.get<int>("game.objective.blue.collected") == blue_collected_before);
}
