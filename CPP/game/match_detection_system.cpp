#include "game/match_detection_system.hpp"
#include <vector>
#include <unordered_set>
#include <queue>
#include <limits>

void MatchDetectionSystem::update(ComponentStorage& storage, const Blackboard& blackboard) {
    int rows = blackboard.get<int>("grid.rows");
    int cols = blackboard.get<int>("grid.cols");

    // Step 1: Build grid lookup — 2D array indexed by [col][row]
    // Use max uint32_t as sentinel for "no entity" since entity IDs start at 0.
    static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();
    std::vector<std::vector<Entity>> grid(cols, std::vector<Entity>(rows, NO_ENTITY));

    auto gp_entities = storage.entities_with_component<GridPosition>();
    for (Entity entity : gp_entities) {
        if (!storage.has_component<BlockType>(entity)) continue;
        if (storage.has_component<Falling>(entity)) continue;

        auto gp = storage.get_component<GridPosition>(entity);
        int col = gp->get().col;
        int row = gp->get().row;

        if (col >= 0 && col < cols && row >= 0 && row < rows) {
            grid[col][row] = entity;
        }
    }

    // Step 2: Flood-fill to discover connected regions
    std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
    std::unordered_set<Entity> should_be_matched;

    // Direction offsets for 4-connected neighbors (up, down, left, right)
    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            if (visited[c][r] || grid[c][r] == NO_ENTITY) continue;

            // BFS flood-fill from (c, r)
            Entity start_entity = grid[c][r];
            auto bt = storage.get_component<BlockType>(start_entity);
            const std::string& target_color = bt->get().gem_color;

            std::vector<Entity> region;
            std::queue<std::pair<int, int>> frontier;
            frontier.push({c, r});
            visited[c][r] = true;

            while (!frontier.empty()) {
                auto [cc, cr] = frontier.front();
                frontier.pop();
                region.push_back(grid[cc][cr]);

                for (int d = 0; d < 4; ++d) {
                    int nc = cc + dx[d];
                    int nr = cr + dy[d];

                    if (nc < 0 || nc >= cols || nr < 0 || nr >= rows) continue;
                    if (visited[nc][nr] || grid[nc][nr] == NO_ENTITY) continue;

                    auto nbt = storage.get_component<BlockType>(grid[nc][nr]);
                    if (nbt->get().gem_color == target_color) {
                        visited[nc][nr] = true;
                        frontier.push({nc, nr});
                    }
                }
            }

            // Step 3: If region >= minimum match size, mark all for Matched
            if (region.size() >= 3) {
                for (Entity e : region) {
                    should_be_matched.insert(e);
                }
            }
        }
    }

    // Step 4: Diff — add Matched to new, remove from stale
    // Add Matched to entities that should be matched but aren't yet
    for (Entity e : should_be_matched) {
        if (!storage.has_component<Matched>(e)) {
            storage.add_component<Matched>(e, Matched{});
        }
    }

    // Remove Matched from entities that shouldn't be matched anymore
    auto matched_entities = storage.entities_with_component<Matched>();
    for (Entity e : matched_entities) {
        if (should_be_matched.find(e) == should_be_matched.end()) {
            storage.remove_component<Matched>(e);
        }
    }
}
