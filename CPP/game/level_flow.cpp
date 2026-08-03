#include "game/level_flow.hpp"

#include "engine/ecs/blackboard.hpp"
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/components.hpp"
#include "engine/ecs/destruction.hpp"
#include "game/game_state_system.hpp"
#include "game/block_spawn_system.hpp"

#include <string>

void advance_level_if_complete(EntityManager& entity_manager,
                               ComponentStorage& storage,
                               Blackboard& blackboard,
                               GameStateSystem& game_state_system,
                               BlockSpawnSystem& block_spawn_system) {
    if (blackboard.get_or<std::string>("game.state", "playing") != "level_complete") {
        return;
    }

    int level = blackboard.get<int>("game.level");
    int next = level + 1;

    if (blackboard.has("levels." + std::to_string(next) + ".name")) {
        // Clear the current board: mark every gem, then destroy in one pass.
        for (Entity e : storage.entities_with_component<BlockType>()) {
            storage.add_component<DestroyRequest>(e, DestroyRequest{});
        }
        destroy_marked_entities(entity_manager, storage);

        // Start the next level (resets moves/objectives/state -> "playing")
        // and fill a fresh board.
        game_state_system.init_level(next, blackboard);
        block_spawn_system.initial_spawn(entity_manager, storage, blackboard);
    } else {
        // No further level — the player has cleared the game.
        blackboard.set<std::string>("game.state", "victory");
    }
}
