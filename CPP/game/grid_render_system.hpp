#ifndef GRID_RENDER_SYSTEM_HPP
#define GRID_RENDER_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * GridRenderSystem
 *
 * Converts grid coordinates to world-space Position using pure arithmetic.
 * Reads GridPosition components and Blackboard grid config (offset_x,
 * offset_y, cell_size), then writes Position.x and Position.y.
 *
 * Formula:
 *   world_x = offset_x + col * cell_size
 *   world_y = offset_y + visual_row * cell_size
 *
 * No SDL dependency — fully testable without SDL initialization.
 */
class GridRenderSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard);
};

#endif // GRID_RENDER_SYSTEM_HPP
