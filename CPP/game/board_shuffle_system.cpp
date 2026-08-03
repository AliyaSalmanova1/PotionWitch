#include "game/board_shuffle_system.hpp"
#include <vector>
#include <queue>
#include <limits>
#include <random>

static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();
static constexpr int MAX_SHUFFLE_RETRIES = 1000;

/// Read-only match check: returns true if the grid contains at least one
/// connected group of 3+ same-colored gems using 4-connected flood-fill.
/// Does NOT modify ComponentStorage.
static bool board_has_matches(const ComponentStorage& storage,
                              int rows, int cols) {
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

    std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            if (visited[c][r] || grid[c][r] == NO_ENTITY) continue;

            Entity start_entity = grid[c][r];
            auto bt = storage.get_component<BlockType>(start_entity);
            const std::string& target_color = bt->get().gem_color;

            int region_size = 0;
            std::queue<std::pair<int, int>> frontier;
            frontier.push({c, r});
            visited[c][r] = true;

            while (!frontier.empty()) {
                auto [cc, cr] = frontier.front();
                frontier.pop();
                ++region_size;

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

            if (region_size >= 3) return true;
        }
    }
    return false;
}

void BoardShuffleSystem::update(ComponentStorage& storage, Blackboard& blackboard) {
    // --- IDLE state ---
    if (state_ == ShuffleState::IDLE) {
        // Check preconditions: board must be settled (no Falling) and
        // have no existing matches (no Matched)
        auto matched = storage.entities_with_component<Matched>();
        if (!matched.empty()) return;

        auto falling = storage.entities_with_component<Falling>();
        if (!falling.empty()) return;

        // No matches and no falling — transition to WIGGLING
        state_ = ShuffleState::WIGGLING;
        wiggle_timer_ = 0.0f;
        blackboard.set<bool>("shuffle.active", true);

        // Enable wiggle animation on all gem entities
        float wiggle_fd = blackboard.get<float>("shuffle.frame_duration");
        auto anim_entities = storage.entities_with_component<Animation>();
        for (Entity entity : anim_entities) {
            if (!storage.has_component<BlockType>(entity)) continue;
            auto anim_opt = storage.get_component<Animation>(entity);
            if (!anim_opt.has_value()) continue;
            Animation& anim = anim_opt->get();
            anim.playing = true;
            anim.frame_duration = wiggle_fd;
        }
        return;
    }

    // --- WIGGLING state ---
    if (state_ == ShuffleState::WIGGLING) {
        double delta_time = blackboard.get<double>("delta_time");
        wiggle_timer_ += static_cast<float>(delta_time);

        float wiggle_seconds = blackboard.get<float>("shuffle.wiggle_seconds");
        if (wiggle_timer_ < wiggle_seconds) return;

        // Timer expired — transition to SHUFFLED (fall through)
        state_ = ShuffleState::SHUFFLED;
    }

    // --- SHUFFLED state ---
    if (state_ == ShuffleState::SHUFFLED) {
        int rows = blackboard.get<int>("grid.rows");
        int cols = blackboard.get<int>("grid.cols");
        auto gem_colors = blackboard.get<std::vector<std::string>>("grid.gem_colors");
        int atlas_columns = blackboard.get<int>("atlas.columns");
        int num_colors = static_cast<int>(gem_colors.size());

        // Set up RNG — use fixed seed if available
        std::mt19937 gen(blackboard.has("game.random_seed")
            ? static_cast<unsigned>(blackboard.get<int>("game.random_seed"))
            : std::random_device{}());
        std::uniform_int_distribution<int> color_dist(0, num_colors - 1);

        // Collect all gem entities (those with GridPosition + BlockType)
        auto gp_entities = storage.entities_with_component<GridPosition>();
        std::vector<Entity> gem_entities;
        for (Entity entity : gp_entities) {
            if (storage.has_component<BlockType>(entity)) {
                gem_entities.push_back(entity);
            }
        }

        // Shuffle-and-verify loop
        bool valid = false;
        int retries = 0;

        while (!valid && retries < MAX_SHUFFLE_RETRIES) {
            // Reassign colors
            for (Entity entity : gem_entities) {
                int color_index = color_dist(gen);

                auto bt_opt = storage.get_component<BlockType>(entity);
                if (bt_opt.has_value()) {
                    BlockType& bt = bt_opt->get();
                    bt.gem_color = gem_colors[color_index];
                    bt.color_index = color_index;
                }

                int new_start_frame = color_index * atlas_columns;

                auto ss_opt = storage.get_component<SpriteSheet>(entity);
                if (ss_opt.has_value()) {
                    ss_opt->get().current_frame = new_start_frame;
                }

                auto anim_opt = storage.get_component<Animation>(entity);
                if (anim_opt.has_value()) {
                    anim_opt->get().start_frame = new_start_frame;
                }
            }

            valid = board_has_matches(storage, rows, cols);
            ++retries;
        }

        // Fallback: force 3 horizontal gems in row 0 to the same color
        if (!valid) {
            int forced_color = 0;
            int count = 0;
            for (Entity entity : gem_entities) {
                if (count >= 3) break;
                auto gp_opt = storage.get_component<GridPosition>(entity);
                if (!gp_opt.has_value()) continue;
                if (gp_opt->get().row != 0) continue;

                auto bt_opt = storage.get_component<BlockType>(entity);
                if (bt_opt.has_value()) {
                    bt_opt->get().gem_color = gem_colors[forced_color];
                    bt_opt->get().color_index = forced_color;
                }

                int new_start_frame = forced_color * atlas_columns;

                auto ss_opt = storage.get_component<SpriteSheet>(entity);
                if (ss_opt.has_value()) {
                    ss_opt->get().current_frame = new_start_frame;
                }

                auto anim_opt = storage.get_component<Animation>(entity);
                if (anim_opt.has_value()) {
                    anim_opt->get().start_frame = new_start_frame;
                }

                ++count;
            }
        }

        // Reset animation state: playing=false, current_frame=start_frame
        for (Entity entity : gem_entities) {
            auto anim_opt = storage.get_component<Animation>(entity);
            if (anim_opt.has_value()) {
                Animation& anim = anim_opt->get();
                anim.playing = false;
                anim.current_frame = anim.start_frame;
            }
        }

        // Transition back to IDLE
        state_ = ShuffleState::IDLE;
        blackboard.set<bool>("shuffle.active", false);
    }
}
