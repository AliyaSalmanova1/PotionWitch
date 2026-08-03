#include "game/block_spawn_system.hpp"
#include <random>
#include <limits>
#include <string>

namespace {
// The AnimationState a gem STARTS in is data-driven: GameData.json's
// "initial_animation_states" maps gem color -> state name, loaded into
// anim_def.gem_<color>.initial_state. Defaults to "idle" when not set.
// AnimationStateSystem applies that state's anim_def.gem_<color>.<state>.*
// definition on the gem's first frame.
std::string initial_state_for(const Blackboard& blackboard,
                              const std::string& gem_color) {
    std::string key = "anim_def.gem_" + gem_color + ".initial_state";
    if (blackboard.has(key)) {
        return blackboard.get<std::string>(key);
    }
    return "idle";
}
}  // namespace

void BlockSpawnSystem::initial_spawn(EntityManager& em, ComponentStorage& storage,
                                     const Blackboard& blackboard) {
    // Read grid config from Blackboard
    int rows = blackboard.get<int>("grid.rows");
    int cols = blackboard.get<int>("grid.cols");
    int cell_size = blackboard.get<int>("grid.cell_size");
    auto gem_colors = blackboard.get<std::vector<std::string>>("grid.gem_colors");

    // Read atlas config from Blackboard
    std::string atlas_filename = blackboard.get<std::string>("atlas.filename");
    int frame_width = blackboard.get<int>("atlas.frame_width");
    int frame_height = blackboard.get<int>("atlas.frame_height");
    int atlas_columns = blackboard.get<int>("atlas.columns");

    int num_colors = static_cast<int>(gem_colors.size());
    int total_frames = atlas_columns * num_colors;

    // Random color selection — use fixed seed if set on Blackboard
    std::mt19937 gen(blackboard.has("game.random_seed")
        ? static_cast<unsigned>(blackboard.get<int>("game.random_seed"))
        : std::random_device{}());
    std::uniform_int_distribution<int> color_dist(0, num_colors - 1);
    std::uniform_int_distribution<int> frame_offset(0, 7);
    std::uniform_real_distribution<float> duration_var(-0.04f, 0.04f);

    // Create one entity per grid cell
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            Entity entity = em.create_entity();

            // GridPosition
            storage.add_component<GridPosition>(entity, GridPosition{
                col, row, static_cast<float>(row)
            });

            // BlockType — random color
            int color_index = color_dist(gen);
            storage.add_component<BlockType>(entity, BlockType{
                gem_colors[color_index], color_index, false
            });

            // SpriteSheet — start on this color's first frame
            int start_frame = color_index * atlas_columns;
            storage.add_component<SpriteSheet>(entity, SpriteSheet{
                atlas_filename, frame_width, frame_height,
                atlas_columns, total_frames, start_frame
            });

            // Animation — 8-frame looping rotation, random offset + duration
            int random_start = start_frame + frame_offset(gen);
            float frame_duration = 0.12f + duration_var(gen);
            storage.add_component<Animation>(entity, Animation{
                random_start,                   // current_frame
                start_frame,                    // start_frame
                8,                              // frame_count
                frame_duration,                 // frame_duration
                0.0f,                           // elapsed
                true,                           // looping
                false,                          // playing
                false                           // finished
            });

            // AnimationState — the start state is data-driven (initial_animation_states
            // in GameData.json); AnimationStateSystem applies anim_def.gem_<color>.<state>.*
            storage.add_component<AnimationState>(entity,
                AnimationState{initial_state_for(blackboard, gem_colors[color_index]), "", false});

            // Position — placeholder, GridRenderSystem overwrites
            storage.add_component<Position>(entity, Position{0.0f, 0.0f});

            // Size — matches cell_size
            storage.add_component<Size>(entity, Size{
                static_cast<float>(cell_size),
                static_cast<float>(cell_size)
            });
        }
    }
}

void BlockSpawnSystem::update(EntityManager& em, ComponentStorage& storage,
                              const Blackboard& blackboard) {
    static constexpr Entity NO_ENTITY = std::numeric_limits<Entity>::max();

    // Read grid config from Blackboard
    int rows = blackboard.get<int>("grid.rows");
    int cols = blackboard.get<int>("grid.cols");
    int cell_size = blackboard.get<int>("grid.cell_size");
    auto gem_colors = blackboard.get<std::vector<std::string>>("grid.gem_colors");

    // Read atlas config from Blackboard
    std::string atlas_filename = blackboard.get<std::string>("atlas.filename");
    int frame_width = blackboard.get<int>("atlas.frame_width");
    int frame_height = blackboard.get<int>("atlas.frame_height");
    int atlas_columns = blackboard.get<int>("atlas.columns");

    // Read physics config
    float fall_speed = blackboard.get<float>("physics.fall_speed");

    int num_colors = static_cast<int>(gem_colors.size());
    int total_frames = atlas_columns * num_colors;

    // Random color selection — use fixed seed if set on Blackboard
    std::mt19937 gen(blackboard.has("game.random_seed")
        ? static_cast<unsigned>(blackboard.get<int>("game.random_seed"))
        : std::random_device{}());
    std::uniform_int_distribution<int> color_dist(0, num_colors - 1);
    std::uniform_int_distribution<int> frame_offset(0, 7);
    std::uniform_real_distribution<float> duration_var(-0.04f, 0.04f);

    // Build grid lookup INCLUDING Falling entities (those cells are occupied)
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

    // For each column, count empty rows then spawn new gems with
    // uniform visual offset (same as BlockPhysicsSystem gap detection)
    for (int col = 0; col < cols; ++col) {
        int gap_count = 0;
        for (int row = 0; row < rows; ++row) {
            if (grid[col][row] == NO_ENTITY) {
                ++gap_count;
            }
        }
        if (gap_count == 0) continue;

        for (int row = 0; row < rows; ++row) {
            if (grid[col][row] == NO_ENTITY) {
                int target_row = row;

                Entity entity = em.create_entity();

                // GridPosition — visual_row uses same offset as falling gems
                storage.add_component<GridPosition>(entity, GridPosition{
                    col, target_row, static_cast<float>(target_row + gap_count)
                });

                // BlockType — random color
                int color_index = color_dist(gen);
                storage.add_component<BlockType>(entity, BlockType{
                    gem_colors[color_index], color_index, false
                });

                // SpriteSheet — start on this color's first frame
                int start_frame = color_index * atlas_columns;
                storage.add_component<SpriteSheet>(entity, SpriteSheet{
                    atlas_filename, frame_width, frame_height,
                    atlas_columns, total_frames, start_frame
                });

                // Animation — 8-frame looping rotation, random offset + duration
                int random_start = start_frame + frame_offset(gen);
                float frame_duration = 0.12f + duration_var(gen);
                storage.add_component<Animation>(entity, Animation{
                    random_start,                   // current_frame
                    start_frame,                    // start_frame
                    8,                              // frame_count
                    frame_duration,                 // frame_duration
                    0.0f,                           // elapsed
                    true,                           // looping
                    false,                          // playing
                    false                           // finished
                });

                // AnimationState — the start state is data-driven (initial_animation_states
                // in GameData.json); AnimationStateSystem applies anim_def.gem_<color>.<state>.*
                storage.add_component<AnimationState>(entity,
                    AnimationState{initial_state_for(blackboard, gem_colors[color_index]), "", false});

                // Position — placeholder, GridRenderSystem overwrites
                storage.add_component<Position>(entity, Position{0.0f, 0.0f});

                // Size — matches cell_size
                storage.add_component<Size>(entity, Size{
                    static_cast<float>(cell_size),
                    static_cast<float>(cell_size)
                });

                // Falling — animate from above grid to target row
                storage.add_component<Falling>(entity, Falling{
                    target_row, fall_speed
                });
            }
        }
    }
}
