#include "game/game_state_system.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

void GameStateSystem::init_level(int level_number, Blackboard& blackboard) {
    blackboard.set<int>("game.level", level_number);

    std::string prefix = "levels." + std::to_string(level_number);

    int moves = blackboard.get<int>(prefix + ".moves");
    blackboard.set<int>("game.moves_remaining", moves);

    int objective_count = blackboard.get<int>(prefix + ".objective_count");

    std::vector<std::string> objective_colors;
    for (int i = 0; i < objective_count; ++i) {
        std::string obj_prefix = prefix + ".objective." + std::to_string(i);
        std::string color = blackboard.get<std::string>(obj_prefix + ".type");
        int target = blackboard.get<int>(obj_prefix + ".target");

        blackboard.set<int>("game.objective." + color + ".target", target);
        blackboard.set<int>("game.objective." + color + ".collected", 0);

        objective_colors.push_back(color);
    }

    blackboard.set<std::vector<std::string>>("game.objective_colors", objective_colors);
    blackboard.set<std::string>("game.state", "playing");
}

void GameStateSystem::update(ComponentStorage& storage, Blackboard& blackboard) {
    std::string state = blackboard.get<std::string>("game.state");
    if (state != "playing") {
        return;
    }

    // Scan entities with DestroyRequest and count destroyed gems by color
    auto destroyed_entities = storage.entities_with_component<DestroyRequest>();
    std::unordered_map<std::string, int> destroyed_by_color;

    for (Entity entity : destroyed_entities) {
        if (storage.has_component<BlockType>(entity)) {
            auto bt = storage.get_component<BlockType>(entity);
            destroyed_by_color[bt->get().gem_color]++;
        }
    }

    if (destroyed_by_color.empty()) {
        return; // No move this frame
    }

    // Move counting: decrement by 1
    int moves_remaining = blackboard.get<int>("game.moves_remaining");
    moves_remaining -= 1;
    blackboard.set<int>("game.moves_remaining", moves_remaining);

    // Objective tracking
    auto objective_colors = blackboard.get<std::vector<std::string>>("game.objective_colors");
    for (const auto& color : objective_colors) {
        auto it = destroyed_by_color.find(color);
        if (it != destroyed_by_color.end()) {
            int count = it->second;
            int target = blackboard.get<int>("game.objective." + color + ".target");
            int collected = blackboard.get<int>("game.objective." + color + ".collected");

            collected += count;
            target = std::max(0, target - count);

            blackboard.set<int>("game.objective." + color + ".target", target);
            blackboard.set<int>("game.objective." + color + ".collected", collected);
        }
    }

    // State transitions: check level_complete FIRST
    bool all_met = true;
    for (const auto& color : objective_colors) {
        int target = blackboard.get<int>("game.objective." + color + ".target");
        if (target > 0) {
            all_met = false;
            break;
        }
    }

    if (all_met) {
        blackboard.set<std::string>("game.state", "level_complete");
    } else if (moves_remaining <= 0) {
        blackboard.set<std::string>("game.state", "game_over");
    }
}
