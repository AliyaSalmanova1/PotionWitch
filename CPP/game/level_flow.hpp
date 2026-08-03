#ifndef LEVEL_FLOW_HPP
#define LEVEL_FLOW_HPP

// Forward declarations
class EntityManager;
class ComponentStorage;
class Blackboard;
class GameStateSystem;
class BlockSpawnSystem;

/**
 * Advance to the next level when the current one is complete.
 *
 * GameStateSystem sets game.state = "level_complete" once a level's objectives
 * are met, then early-returns on every later frame (state != "playing"). This
 * helper, called once per frame right after GameStateSystem::update, performs
 * the transition that GameStateSystem deliberately does not:
 *
 *   - if game.state != "level_complete": do nothing.
 *   - else if a next level exists (levels.{level+1}.name present): clear the
 *     board (mark every BlockType entity with DestroyRequest, then
 *     destroy_marked_entities), call init_level(next), and respawn the board.
 *   - else (no further level): set game.state = "victory".
 *
 * Kept out of GameStateSystem so its terminal-state-immutability tests hold.
 */
void advance_level_if_complete(EntityManager& entity_manager,
                               ComponentStorage& storage,
                               Blackboard& blackboard,
                               GameStateSystem& game_state_system,
                               BlockSpawnSystem& block_spawn_system);

#endif // LEVEL_FLOW_HPP
