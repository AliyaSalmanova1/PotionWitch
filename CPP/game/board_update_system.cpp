#include "game/board_update_system.hpp"
#include "game/scoring.hpp"
#include <vector>
#include <unordered_set>
#include <queue>
#include <limits>

void BoardUpdateSystem::update(ComponentStorage& storage, Blackboard& blackboard) {
    int rows = blackboard.get<int>("grid.rows");
    int cols = blackboard.get<int>("grid.cols");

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

    // Direction offsets for 4-connected neighbors
    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    // Track entities already processed to avoid double-counting
    std::unordered_set<Entity> processed;

    // Scan for selected + matched entities
    auto bt_entities = storage.entities_with_component<BlockType>();
    for (Entity entity : bt_entities) {
        auto bt = storage.get_component<BlockType>(entity);
        if (!bt->get().is_selected) continue;
        if (!storage.has_component<Matched>(entity)) continue;
        if (processed.count(entity)) continue;

        // Get the gem color and grid position of the selected entity
        const std::string& target_color = bt->get().gem_color;
        auto gp = storage.get_component<GridPosition>(entity);
        if (!gp.has_value()) continue;
        int start_col = gp->get().col;
        int start_row = gp->get().row;

        // Flood-fill to collect the connected same-color Matched group
        std::vector<Entity> group;
        std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
        std::queue<std::pair<int, int>> frontier;

        if (start_col >= 0 && start_col < cols && start_row >= 0 && start_row < rows) {
            frontier.push({start_col, start_row});
            visited[start_col][start_row] = true;
        }

        while (!frontier.empty()) {
            auto [cc, cr] = frontier.front();
            frontier.pop();

            Entity e = grid[cc][cr];
            if (e == NO_ENTITY) continue;
            if (!storage.has_component<Matched>(e)) continue;

            auto ebt = storage.get_component<BlockType>(e);
            if (!ebt.has_value()) continue;
            if (ebt->get().gem_color != target_color) continue;

            group.push_back(e);

            for (int d = 0; d < 4; ++d) {
                int nc = cc + dx[d];
                int nr = cr + dy[d];
                if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
                if (visited[nc][nr]) continue;
                visited[nc][nr] = true;
                frontier.push({nc, nr});
            }
        }

        // Compute score
        int table_3 = blackboard.get<int>("scoring.3_match");
        int table_4 = blackboard.get<int>("scoring.4_match");
        int table_5 = blackboard.get<int>("scoring.5_match");
        int table_6 = blackboard.get<int>("scoring.6_match");
        int table_7 = blackboard.get<int>("scoring.7_match");

        int base_score = compute_score(static_cast<int>(group.size()),
                                       table_3, table_4, table_5, table_6, table_7);
        int cascade_depth = blackboard.get_or<int>("game.cascade_depth", 1);
        long long scaled_score = static_cast<long long>(base_score) * cascade_depth;
        if (scaled_score > std::numeric_limits<int>::max()) {
            scaled_score = std::numeric_limits<int>::max();
        }
        int score = static_cast<int>(scaled_score);

        // Add DestroyRequest to all entities in the group
        for (Entity e : group) {
            if (!storage.has_component<DestroyRequest>(e)) {
                storage.add_component<DestroyRequest>(e, DestroyRequest{});
            }
            processed.insert(e);
        }

        // Accumulate score and advance cascade depth for the next score before settle
        int current_score = blackboard.get_or<int>("game.score", 0);
        long long total_score = static_cast<long long>(current_score) + score;
        if (total_score > std::numeric_limits<int>::max()) {
            total_score = std::numeric_limits<int>::max();
        }
        blackboard.set<int>("game.score", static_cast<int>(total_score));
        blackboard.set<int>("game.cascade_depth", cascade_depth + 1);
    }

    // Reset is_selected on ALL BlockType entities
    for (Entity entity : bt_entities) {
        auto bt = storage.get_component<BlockType>(entity);
        if (bt.has_value()) {
            bt->get().is_selected = false;
        }
    }
}