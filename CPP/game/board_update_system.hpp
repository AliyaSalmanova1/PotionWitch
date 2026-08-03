#ifndef BOARD_UPDATE_SYSTEM_HPP
#define BOARD_UPDATE_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * BoardUpdateSystem
 * Processes clicked match groups by collecting the connected group via
 * flood-fill, computing the score, attaching DestroyRequest to all group
 * members, writing the cumulative score to the Blackboard, and resetting
 * is_selected on all entities. No SDL dependency.
 */
class BoardUpdateSystem {
public:
    void update(ComponentStorage& storage, Blackboard& blackboard);
};

#endif // BOARD_UPDATE_SYSTEM_HPP
