#ifndef MATCH_DETECTION_SYSTEM_HPP
#define MATCH_DETECTION_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * MatchDetectionSystem
 *
 * Scans the grid each frame for connected regions of 3 or more
 * same-colored blocks using 4-connected flood-fill. Adds the Matched
 * tag component to all entities in valid match groups and removes it
 * from entities that are no longer part of a valid match group.
 *
 * Pure logic — no SDL dependency. Fully testable without SDL
 * initialization.
 *
 * Reads: GridPosition, BlockType, Falling (from ComponentStorage),
 *        grid.rows, grid.cols (from Blackboard)
 * Writes: Matched (add/remove on ComponentStorage)
 */
class MatchDetectionSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard);
};

#endif // MATCH_DETECTION_SYSTEM_HPP
