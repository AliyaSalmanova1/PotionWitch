#ifndef BLOCK_SPAWN_SYSTEM_HPP
#define BLOCK_SPAWN_SYSTEM_HPP

#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * BlockSpawnSystem
 *
 * Fills the grid with gem entities at startup and spawns new gems per-frame
 * to fill empty rows after blocks fall. Reads grid and atlas configuration
 * from the Blackboard, then creates entities with GridPosition, BlockType,
 * SpriteSheet, Animation, Position, and Size.
 *
 * initial_spawn: fills the entire grid at startup.
 * update: per-frame method that spawns new gems at empty top rows with
 *         Falling component so they animate into place.
 *
 * Random color selection uses <random> with a uniform distribution
 * over the gem_colors vector.
 */
class BlockSpawnSystem {
public:
    void initial_spawn(EntityManager& em, ComponentStorage& storage,
                       const Blackboard& blackboard);
    void update(EntityManager& em, ComponentStorage& storage,
                const Blackboard& blackboard);
};

#endif // BLOCK_SPAWN_SYSTEM_HPP
