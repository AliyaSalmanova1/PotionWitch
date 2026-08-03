#include "game/block_physics_system.hpp"
#include <vector>
#include <limits>

static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();

void BlockPhysicsSystem::update(ComponentStorage& storage, Blackboard& blackboard) {
    // ---------------------------------------------------------------
    // Phase 1 — Falling Animation
    // ---------------------------------------------------------------
    double delta_time = blackboard.get<double>("delta_time");

    // Copy entity list to avoid iterator invalidation when removing Falling
    auto falling_entities = storage.entities_with_component<Falling>();
    std::vector<Entity> falling_list(falling_entities.begin(), falling_entities.end());

    for (Entity entity : falling_list) {
        auto gp_opt = storage.get_component<GridPosition>(entity);
        auto fall_opt = storage.get_component<Falling>(entity);
        if (!gp_opt.has_value() || !fall_opt.has_value()) continue;

        GridPosition& gp = gp_opt->get();
        const Falling& falling = fall_opt->get();

        gp.visual_row -= falling.speed * static_cast<float>(delta_time);

        if (gp.visual_row <= static_cast<float>(falling.target_row)) {
            gp.row = falling.target_row;
            gp.visual_row = static_cast<float>(falling.target_row);
            storage.remove_component<Falling>(entity);
        }
    }

    // ---------------------------------------------------------------
    // Phase 2 — Gap Detection
    // ---------------------------------------------------------------
    int rows = blackboard.get<int>("grid.rows");
    int cols = blackboard.get<int>("grid.cols");
    float fall_speed = blackboard.get<float>("physics.fall_speed");

    // Build grid lookup INCLUDING Falling entities at their target row
    // (gp.row was already set to target_row when Falling was assigned).
    // This prevents gap detection from treating in-flight target rows as
    // empty, which would cause gems to fall through occupied cells.
    std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));

    auto gp_entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : gp_entities) {
        if (!storage.has_component<BlockType>(entity)) continue;

        auto gp_opt = storage.get_component<GridPosition>(entity);
        if (!gp_opt.has_value()) continue;
        const GridPosition& gp = gp_opt->get();

        if (gp.col >= 0 && gp.col < cols && gp.row >= 0 && gp.row < rows) {
            grid[gp.col][gp.row] = entity;
        }
    }

    // Scan each column bottom-to-top, tracking next available row.
    // First pass: count gaps so we know the uniform offset.
    // Second pass: assign Falling with visual_row = target + gap_count
    // so every gem in the column starts the same distance above its
    // target, preserving relative spacing and preventing overlap.
    for (int col = 0; col < cols; ++col) {
        // Count total gaps (empty rows) in this column
        int gap_count = 0;
        for (int row = 0; row < rows; ++row) {
            if (grid[col][row] == NO_ENTITY) {
                ++gap_count;
            }
        }

        if (gap_count == 0) continue;  // No gaps — nothing to drop

        int next_available_row = 0;
        for (int row = 0; row < rows; ++row) {
            if (grid[col][row] != NO_ENTITY) {
                Entity e = grid[col][row];
                if (row > next_available_row && !storage.has_component<Falling>(e)) {
                    storage.add_component<Falling>(e, Falling{next_available_row, fall_speed});
                    // Set visual_row so all gems share the same offset
                    // (gap_count) above their target row.
                    auto gp_mut = storage.get_component<GridPosition>(e);
                    if (gp_mut.has_value()) {
                        gp_mut->get().row = next_available_row;
                        gp_mut->get().visual_row = static_cast<float>(next_available_row + gap_count);
                    }
                }
                ++next_available_row;
            }
        }
    }
    if (storage.entities_with_component<Falling>().empty()) {
        blackboard.set<int>("game.cascade_depth", 1);
    }

}