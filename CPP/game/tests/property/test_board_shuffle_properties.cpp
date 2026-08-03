/**
 * Property-based tests for BoardShuffleSystem invariants.
 *
 * These tests verify universal properties for the board shuffle system
 * across many randomly generated gem configurations:
 * - Match guarantee after shuffle
 * - No-op when matches exist
 * - No-op when falling exists
 * - Shuffle component consistency
 * - Input blocking flag consistency
 * - Deterministic shuffle with fixed seed
 *
 * Testing Framework: Catch2 with manual random generation
 * Constants: NUM_OUTER_TESTS = 10, NUM_INNER_TESTS = 5
 *
 * Requirements tested: 1.3, 1.4, 3.1–3.4, 4.1, 4.2, 5.1–5.3, 8.1,
 *                      10.4, 10.5, 10.6
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/blackboard.hpp"
#include "game/board_shuffle_system.hpp"
#include "game/match3_input_system.hpp"
#include <random>
#include <vector>
#include <string>
#include <set>
#include <queue>
#include <limits>
#include <algorithm>

// Configurable test iteration counts
constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

static constexpr float SHUFFLE_FD = 0.03f;
static constexpr float WIGGLE_SECONDS = 1.5f;
static constexpr int ATLAS_COLUMNS = 8;
static const std::vector<std::string> GEM_COLORS = {"red", "blue", "green", "yellow", "purple", "orange"};

/// Helper: set up Blackboard with all required keys
static void setup_blackboard(Blackboard& bb, double delta_time = 0.016) {
    bb.set<float>("shuffle.wiggle_seconds", WIGGLE_SECONDS);
    bb.set<float>("shuffle.frame_duration", SHUFFLE_FD);
    bb.set<int>("grid.rows", 8);
    bb.set<int>("grid.cols", 8);
    bb.set<std::vector<std::string>>("grid.gem_colors", GEM_COLORS);
    bb.set<int>("atlas.columns", ATLAS_COLUMNS);
    bb.set<double>("delta_time", delta_time);
}

/// Helper: add a gem entity with all required components
static Entity add_gem(EntityManager& em, ComponentStorage& storage,
                      int col, int row, int color_index,
                      float base_fd = 0.12f) {
    Entity e = em.create_entity();
    storage.add_component<GridPosition>(e, GridPosition{col, row, static_cast<float>(row)});
    storage.add_component<BlockType>(e, BlockType{
        GEM_COLORS[color_index], color_index, false
    });
    int start_frame = color_index * ATLAS_COLUMNS;
    storage.add_component<SpriteSheet>(e, SpriteSheet{
        "gems_atlas.png", 64, 64, ATLAS_COLUMNS, 48, start_frame
    });
    storage.add_component<Animation>(e, Animation{
        start_frame, start_frame, 8, base_fd, 0.0f, true, false, false
    });
    storage.add_component<Position>(e, Position{0.0f, 0.0f});
    storage.add_component<Size>(e, Size{64.0f, 64.0f});
    return e;
}

/// Helper: generate a random 8x8 board
static std::vector<Entity> generate_random_board(
    EntityManager& em, ComponentStorage& storage, std::mt19937& gen) {
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(GEM_COLORS.size()) - 1);
    std::uniform_real_distribution<float> fd_dist(0.08f, 0.16f);

    std::vector<Entity> entities;
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int color = color_dist(gen);
            float base_fd = fd_dist(gen);
            entities.push_back(add_gem(em, storage, col, row, color, base_fd));
        }
    }
    return entities;
}

/// Helper: check if board has matches (read-only, same algorithm as system)
static bool check_board_has_matches(const ComponentStorage& storage, int rows, int cols) {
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

    std::vector<std::vector<bool>> visited(cols, std::vector<bool>(rows, false));
    const int dx[] = {0, 0, -1, 1};
    const int dy[] = {-1, 1, 0, 0};

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            if (visited[c][r] || grid[c][r] == NO_ENTITY) continue;
            auto bt = storage.get_component<BlockType>(grid[c][r]);
            const std::string& target = bt->get().gem_color;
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
                    if (nbt->get().gem_color == target) {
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

/// Helper: drive system through full cycle IDLE → WIGGLING → SHUFFLED → IDLE
static void drive_full_cycle(BoardShuffleSystem& system,
                             ComponentStorage& storage,
                             Blackboard& bb) {
    system.update(storage, bb);
    bb.set<double>("delta_time", static_cast<double>(WIGGLE_SECONDS + 0.1f));
    system.update(storage, bb);
}

// ============================================================================
// Property 1: Match guarantee after shuffle
// Feature: 080-15-board-shuffle, Property 1: Match guarantee after shuffle
//
// **Validates: Requirements 4.1, 4.2, 10.4**
// ============================================================================
TEST_CASE("Property: match guarantee after shuffle", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb);
        // Use a deterministic seed per iteration for reproducibility
        int iter_seed = static_cast<int>(inner + 1);
        bb.set<int>("game.random_seed", iter_seed);

        generate_random_board(em, storage, gen);

        // Remove any Matched/Falling so system triggers
        auto matched = storage.entities_with_component<Matched>();
        for (Entity e : matched) storage.remove_component<Matched>(e);
        auto falling = storage.entities_with_component<Falling>();
        for (Entity e : falling) storage.remove_component<Falling>(e);

        BoardShuffleSystem system;
        drive_full_cycle(system, storage, bb);

        CHECK(check_board_has_matches(storage, 8, 8));
    }
}

// ============================================================================
// Property 2: No-op when matches exist
// Feature: 080-15-board-shuffle, Property 2: No-op when matches exist
//
// **Validates: Requirements 1.3, 10.5**
// ============================================================================
TEST_CASE("Property: no-op when matches exist", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb);

        auto entities = generate_random_board(em, storage, gen);

        // Add Matched to at least one entity
        std::uniform_int_distribution<int> idx_dist(0, static_cast<int>(entities.size()) - 1);
        int match_idx = idx_dist(gen);
        storage.add_component<Matched>(entities[match_idx], Matched{});

        // Capture component state before
        struct GemState {
            std::string gem_color;
            int color_index;
            int ss_frame;
            int anim_start;
            bool playing;
        };
        std::vector<GemState> before;
        for (Entity e : entities) {
            auto bt = storage.get_component<BlockType>(e);
            auto ss = storage.get_component<SpriteSheet>(e);
            auto anim = storage.get_component<Animation>(e);
            before.push_back({
                bt->get().gem_color, bt->get().color_index,
                ss->get().current_frame, anim->get().start_frame,
                anim->get().playing
            });
        }

        BoardShuffleSystem system;
        system.update(storage, bb);

        // System should remain IDLE
        CHECK(system.get_state() == BoardShuffleSystem::ShuffleState::IDLE);

        // No component modifications
        for (size_t i = 0; i < entities.size(); ++i) {
            auto bt = storage.get_component<BlockType>(entities[i]);
            auto ss = storage.get_component<SpriteSheet>(entities[i]);
            auto anim = storage.get_component<Animation>(entities[i]);
            CHECK(bt->get().gem_color == before[i].gem_color);
            CHECK(bt->get().color_index == before[i].color_index);
            CHECK(ss->get().current_frame == before[i].ss_frame);
            CHECK(anim->get().start_frame == before[i].anim_start);
            CHECK(anim->get().playing == before[i].playing);
        }
    }
}

// ============================================================================
// Property 3: No-op when falling exists
// Feature: 080-15-board-shuffle, Property 3: No-op when falling exists
//
// **Validates: Requirements 1.4, 10.6**
// ============================================================================
TEST_CASE("Property: no-op when falling exists", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb);

        auto entities = generate_random_board(em, storage, gen);

        // Remove any Matched but add Falling to at least one entity
        auto matched = storage.entities_with_component<Matched>();
        for (Entity e : matched) storage.remove_component<Matched>(e);

        std::uniform_int_distribution<int> idx_dist(0, static_cast<int>(entities.size()) - 1);
        int fall_idx = idx_dist(gen);
        storage.add_component<Falling>(entities[fall_idx], Falling{0, 8.0f});

        // Capture state before
        struct GemState {
            std::string gem_color;
            int color_index;
            bool playing;
        };
        std::vector<GemState> before;
        for (Entity e : entities) {
            auto bt = storage.get_component<BlockType>(e);
            auto anim = storage.get_component<Animation>(e);
            before.push_back({bt->get().gem_color, bt->get().color_index, anim->get().playing});
        }

        BoardShuffleSystem system;
        system.update(storage, bb);

        CHECK(system.get_state() == BoardShuffleSystem::ShuffleState::IDLE);

        for (size_t i = 0; i < entities.size(); ++i) {
            auto bt = storage.get_component<BlockType>(entities[i]);
            auto anim = storage.get_component<Animation>(entities[i]);
            CHECK(bt->get().gem_color == before[i].gem_color);
            CHECK(bt->get().color_index == before[i].color_index);
            CHECK(anim->get().playing == before[i].playing);
        }
    }
}

// ============================================================================
// Property 4: Shuffle component consistency
// Feature: 080-15-board-shuffle, Property 4: Shuffle component consistency
//
// **Validates: Requirements 3.1, 3.2, 3.3, 3.4**
// ============================================================================
TEST_CASE("Property: shuffle component consistency", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    std::set<std::string> valid_colors(GEM_COLORS.begin(), GEM_COLORS.end());

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb);
        int iter_seed = static_cast<int>(inner + 100);
        bb.set<int>("game.random_seed", iter_seed);

        auto entities = generate_random_board(em, storage, gen);

        // Remove Matched/Falling so shuffle triggers
        auto matched = storage.entities_with_component<Matched>();
        for (Entity e : matched) storage.remove_component<Matched>(e);
        auto falling = storage.entities_with_component<Falling>();
        for (Entity e : falling) storage.remove_component<Falling>(e);

        BoardShuffleSystem system;
        drive_full_cycle(system, storage, bb);

        for (Entity e : entities) {
            auto bt = storage.get_component<BlockType>(e);
            auto ss = storage.get_component<SpriteSheet>(e);
            auto anim = storage.get_component<Animation>(e);
            REQUIRE(bt.has_value());
            REQUIRE(ss.has_value());
            REQUIRE(anim.has_value());

            // gem_color is valid
            CHECK(valid_colors.count(bt->get().gem_color) > 0);

            // SpriteSheet.current_frame = color_index * atlas_columns
            CHECK(ss->get().current_frame == bt->get().color_index * ATLAS_COLUMNS);

            // Animation.start_frame = color_index * atlas_columns
            CHECK(anim->get().start_frame == bt->get().color_index * ATLAS_COLUMNS);

            // Animation.playing = false
            CHECK_FALSE(anim->get().playing);

            // Animation.current_frame = start_frame
            CHECK(anim->get().current_frame == anim->get().start_frame);
        }
    }
}

// ============================================================================
// Property 5: Input blocking flag consistency
// Feature: 080-15-board-shuffle, Property 5: Input blocking flag consistency
//
// **Validates: Requirements 5.1, 5.2, 5.3**
// ============================================================================
TEST_CASE("Property: input blocking flag consistency", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        EntityManager em;
        ComponentStorage storage;
        Blackboard bb;
        setup_blackboard(bb);
        int iter_seed = static_cast<int>(inner + 200);
        bb.set<int>("game.random_seed", iter_seed);

        auto entities = generate_random_board(em, storage, gen);

        // Remove Matched/Falling
        auto matched = storage.entities_with_component<Matched>();
        for (Entity e : matched) storage.remove_component<Matched>(e);
        auto falling = storage.entities_with_component<Falling>();
        for (Entity e : falling) storage.remove_component<Falling>(e);

        BoardShuffleSystem system;

        // IDLE → WIGGLING
        system.update(storage, bb);
        CHECK(system.get_state() == BoardShuffleSystem::ShuffleState::WIGGLING);
        CHECK(bb.get_or<bool>("shuffle.active", false));

        // Verify input is blocked during WIGGLING
        bb.set<bool>("mouse.clicked", true);
        bb.set<double>("mouse.x", 80.0);
        bb.set<double>("mouse.y", 80.0);
        bb.set<float>("grid.offset_x", 48.0f);
        bb.set<float>("grid.offset_y", 48.0f);
        bb.set<int>("grid.cell_size", 64);

        Match3InputSystem input_system;
        input_system.update(storage, bb);

        // No gem should be selected
        for (Entity e : entities) {
            auto bt = storage.get_component<BlockType>(e);
            if (bt.has_value()) {
                CHECK_FALSE(bt->get().is_selected);
            }
        }

        // Complete the cycle
        bb.set<double>("delta_time", static_cast<double>(WIGGLE_SECONDS + 0.1f));
        system.update(storage, bb);

        CHECK(system.get_state() == BoardShuffleSystem::ShuffleState::IDLE);
        CHECK_FALSE(bb.get_or<bool>("shuffle.active", true));
    }
}

// ============================================================================
// Property 6: Deterministic shuffle with fixed seed
// Feature: 080-15-board-shuffle, Property 6: Deterministic shuffle with fixed seed
//
// **Validates: Requirements 8.1**
// ============================================================================
TEST_CASE("Property: deterministic shuffle with fixed seed", "[board_shuffle]") {
    auto seed = GENERATE(take(NUM_OUTER_TESTS, random(0, 1000000)));
    std::mt19937 gen(seed);

    for (int inner = 0; inner < NUM_INNER_TESTS; ++inner) {
        int iter_seed = static_cast<int>(inner + 300);

        // We need to generate the same board twice, so capture the gen state
        auto gen_state = gen;

        // Run 1
        std::vector<std::pair<std::string, int>> results1;
        {
            auto gen_copy = gen_state;
            EntityManager em;
            ComponentStorage storage;
            Blackboard bb;
            setup_blackboard(bb);
            bb.set<int>("game.random_seed", iter_seed);

            auto entities = generate_random_board(em, storage, gen_copy);
            auto matched = storage.entities_with_component<Matched>();
            for (Entity e : matched) storage.remove_component<Matched>(e);
            auto falling = storage.entities_with_component<Falling>();
            for (Entity e : falling) storage.remove_component<Falling>(e);

            BoardShuffleSystem system;
            drive_full_cycle(system, storage, bb);

            std::sort(entities.begin(), entities.end());
            for (Entity e : entities) {
                auto bt = storage.get_component<BlockType>(e);
                if (bt.has_value()) {
                    results1.push_back({bt->get().gem_color, bt->get().color_index});
                }
            }
        }

        // Run 2 (same board, same seed)
        std::vector<std::pair<std::string, int>> results2;
        {
            auto gen_copy = gen_state;
            EntityManager em;
            ComponentStorage storage;
            Blackboard bb;
            setup_blackboard(bb);
            bb.set<int>("game.random_seed", iter_seed);

            auto entities = generate_random_board(em, storage, gen_copy);
            auto matched = storage.entities_with_component<Matched>();
            for (Entity e : matched) storage.remove_component<Matched>(e);
            auto falling = storage.entities_with_component<Falling>();
            for (Entity e : falling) storage.remove_component<Falling>(e);

            BoardShuffleSystem system;
            drive_full_cycle(system, storage, bb);

            std::sort(entities.begin(), entities.end());
            for (Entity e : entities) {
                auto bt = storage.get_component<BlockType>(e);
                if (bt.has_value()) {
                    results2.push_back({bt->get().gem_color, bt->get().color_index});
                }
            }
        }

        // Advance gen past the board generation for next iteration
        gen = gen_state;
        for (int i = 0; i < 128; ++i) gen(); // skip past board generation

        CHECK(results1.size() == results2.size());
        for (size_t i = 0; i < results1.size(); ++i) {
            CHECK(results1[i].first == results2[i].first);
            CHECK(results1[i].second == results2[i].second);
        }
    }
}
