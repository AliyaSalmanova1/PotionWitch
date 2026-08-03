/**
 * Unit tests for advance_level_if_complete (game/level_flow.cpp)
 *
 * Verifies the level-advancement glue that runs after GameStateSystem::update:
 *  - when a next level exists, completing a level advances game.level, resets
 *    state to "playing", and respawns a full board;
 *  - when no further level exists, the game enters the "victory" state;
 *  - it does nothing while the state is still "playing".
 */

#include <catch2/catch_test_macros.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/level_flow.hpp"
#include "game/game_state_system.hpp"
#include "game/block_spawn_system.hpp"

#include <string>
#include <vector>

/// Set up grid/atlas config plus two levels (1 and 2) for init_level/respawn.
static void setup_blackboard(Blackboard& bb) {
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<int>("grid.cell_size", 64);
    bb.set<float>("grid.offset_x", 48.0f);
    bb.set<float>("grid.offset_y", 48.0f);
    bb.set<std::vector<std::string>>("grid.gem_colors",
        {"red", "blue", "green", "yellow", "purple", "orange"});
    bb.set<std::string>("atlas.filename", "gems_atlas.png");
    bb.set<int>("atlas.frame_width", 64);
    bb.set<int>("atlas.frame_height", 64);
    bb.set<int>("atlas.columns", 8);

    // Level 1: one objective (red x1)
    bb.set<std::string>("levels.1.name", "One");
    bb.set<int>("levels.1.moves", 20);
    bb.set<int>("levels.1.objective_count", 1);
    bb.set<std::string>("levels.1.objective.0.type", "red");
    bb.set<int>("levels.1.objective.0.target", 1);

    // Level 2: one objective (blue x1)
    bb.set<std::string>("levels.2.name", "Two");
    bb.set<int>("levels.2.moves", 18);
    bb.set<int>("levels.2.objective_count", 1);
    bb.set<std::string>("levels.2.objective.0.type", "blue");
    bb.set<int>("levels.2.objective.0.target", 1);
    // (no levels.3 — used to exercise the victory path)
}

TEST_CASE("LevelFlow: nothing happens while playing", "[level_flow]") {
    EntityManager em; ComponentStorage storage; Blackboard bb;
    setup_blackboard(bb);
    GameStateSystem gss; BlockSpawnSystem spawn;
    gss.init_level(1, bb);                 // state -> "playing"
    spawn.initial_spawn(em, storage, bb);

    advance_level_if_complete(em, storage, bb, gss, spawn);

    CHECK(bb.get<int>("game.level") == 1);
    CHECK(bb.get<std::string>("game.state") == "playing");
}

TEST_CASE("LevelFlow: level_complete advances to the next level and respawns", "[level_flow]") {
    EntityManager em; ComponentStorage storage; Blackboard bb;
    setup_blackboard(bb);
    GameStateSystem gss; BlockSpawnSystem spawn;
    gss.init_level(1, bb);
    spawn.initial_spawn(em, storage, bb);
    REQUIRE(storage.entities_with_component<GridPosition>().size() == 64);

    bb.set<std::string>("game.state", "level_complete");
    advance_level_if_complete(em, storage, bb, gss, spawn);

    CHECK(bb.get<int>("game.level") == 2);
    CHECK(bb.get<std::string>("game.state") == "playing");
    CHECK(bb.get<int>("game.moves_remaining") == 18);              // level 2 moves
    CHECK(storage.entities_with_component<GridPosition>().size() == 64);  // fresh board
}

TEST_CASE("LevelFlow: completing the last level wins the game", "[level_flow]") {
    EntityManager em; ComponentStorage storage; Blackboard bb;
    setup_blackboard(bb);
    GameStateSystem gss; BlockSpawnSystem spawn;
    gss.init_level(2, bb);                 // start on the last level (no level 3)
    spawn.initial_spawn(em, storage, bb);

    bb.set<std::string>("game.state", "level_complete");
    advance_level_if_complete(em, storage, bb, gss, spawn);

    CHECK(bb.get<std::string>("game.state") == "victory");
    CHECK(bb.get<int>("game.level") == 2);  // unchanged
}
