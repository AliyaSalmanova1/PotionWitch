#ifndef MATCH3_INPUT_SYSTEM_HPP
#define MATCH3_INPUT_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * Match3InputSystem
 * Converts world-space mouse click to grid coordinates and marks the clicked
 * entity as selected if it has both Matched and BlockType components.
 * Pure logic — no SDL dependency.
 */
class Match3InputSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard);
};

#endif // MATCH3_INPUT_SYSTEM_HPP
