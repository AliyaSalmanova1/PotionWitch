#include "game/grid_render_system.hpp"

void GridRenderSystem::update(ComponentStorage& storage, const Blackboard& blackboard) {
    float offset_x = blackboard.get<float>("grid.offset_x");
    float offset_y = blackboard.get<float>("grid.offset_y");
    int cell_size = blackboard.get<int>("grid.cell_size");

    auto entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : entities) {
        auto gp_opt = storage.get_component<GridPosition>(entity);
        auto pos_opt = storage.get_component<Position>(entity);
        if (!gp_opt.has_value() || !pos_opt.has_value()) continue;

        const GridPosition& gp = gp_opt->get();
        Position& pos = pos_opt->get();

        pos.x = offset_x + static_cast<float>(gp.col * cell_size);
        pos.y = offset_y + gp.visual_row * static_cast<float>(cell_size);
    }
}
