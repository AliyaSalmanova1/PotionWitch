#include "game/match3_input_system.hpp"
#include <vector>
#include <cmath>
#include <limits>

void Match3InputSystem::update(ComponentStorage& storage, const Blackboard& blackboard) {
    // Block input during shuffle sequence
    if (blackboard.get_or<bool>("shuffle.active", false)) return;

    // Early exit if no click this frame
    if (!blackboard.get_or<bool>("mouse.clicked", false)) return;

    // Read mouse position (world-space doubles set by InputSystem)
    double mouse_x = blackboard.get<double>("mouse.x");
    double mouse_y = blackboard.get<double>("mouse.y");

    // Read grid layout parameters
    float offset_x = blackboard.get<float>("grid.offset_x");
    float offset_y = blackboard.get<float>("grid.offset_y");
    int cell_size  = blackboard.get<int>("grid.cell_size");
    int rows       = blackboard.get<int>("grid.rows");
    int cols       = blackboard.get<int>("grid.cols");

    // World-to-grid conversion (inverse of GridRenderSystem formula)
    int col = static_cast<int>(std::floor((mouse_x - offset_x) / cell_size));
    int row = static_cast<int>(std::floor((mouse_y - offset_y) / cell_size));

    // Bounds check
    if (col < 0 || col >= cols || row < 0 || row >= rows) return;

    // Build grid lookup: grid[col][row] = Entity (NO_ENTITY = empty)
    static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();
    std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));

    auto gp_entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : gp_entities) {
        if (!storage.has_component<BlockType>(entity)) continue;
        if (storage.has_component<Falling>(entity)) continue;

        auto gp = storage.get_component<GridPosition>(entity);
        int c = gp->get().col;
        int r = gp->get().row;

        if (c >= 0 && c < cols && r >= 0 && r < rows) {
            grid[c][r] = entity;
        }
    }

    // Look up entity at clicked cell
    Entity clicked_entity = grid[col][row];
    if (clicked_entity == NO_ENTITY) return;

    // Select the clicked gem (BoardUpdateSystem will check Matched status)
    if (storage.has_component<BlockType>(clicked_entity)) {
        auto bt = storage.get_component<BlockType>(clicked_entity);
        bt->get().is_selected = true;
    }
}
