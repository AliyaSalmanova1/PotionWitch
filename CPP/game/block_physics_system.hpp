#ifndef BLOCK_PHYSICS_SYSTEM_HPP
#define BLOCK_PHYSICS_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * BlockPhysicsSystem
 *
 * Detects gaps in grid columns after entity destruction, attaches Falling
 * components to unsupported blocks, animates falling by decrementing
 * visual_row each frame, and lands blocks when they reach their target row.
 *
 * Two phases per update:
 *   1. Falling animation — decrement visual_row for all Falling entities
 *   2. Gap detection — scan columns, attach Falling to unsupported blocks
 *
 * No SDL dependency — fully testable without SDL initialization.
 */
class BlockPhysicsSystem {
public:
    void update(ComponentStorage& storage, Blackboard& blackboard);
};

#endif // BLOCK_PHYSICS_SYSTEM_HPP