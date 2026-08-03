#include "game/hud_update_system.hpp"
#include "engine/ecs/components.hpp"
#include <string>

void HudUpdateSystem::update(ComponentStorage& storage, const Blackboard& blackboard) {
    // --- Score ---
    if (blackboard.has("entity.id.hud_score")) {
        Entity e = blackboard.get<Entity>("entity.id.hud_score");
        if (storage.has_component<Text>(e)) {
            int score = blackboard.get_or<int>("game.score", 0);
            int cascade_depth = blackboard.get_or<int>("game.cascade_depth", 1);
            std::string content = "Score: " + std::to_string(score);
            if (cascade_depth > 1) {
                content += " (" + std::to_string(cascade_depth) + "x)";
            }
            storage.get_component<Text>(e)->get().content = content;
        }
    }

    // --- Moves ---
    if (blackboard.has("entity.id.hud_moves")) {
        Entity e = blackboard.get<Entity>("entity.id.hud_moves");
        if (storage.has_component<Text>(e)) {
            int moves = blackboard.get_or<int>("game.moves_remaining", 0);
            storage.get_component<Text>(e)->get().content =
                "Moves: " + std::to_string(moves);
        }
    }

    // --- Level name ---
    if (blackboard.has("entity.id.hud_level_name")) {
        Entity e = blackboard.get<Entity>("entity.id.hud_level_name");
        if (storage.has_component<Text>(e)) {
            int level = blackboard.get_or<int>("game.level", 1);
            std::string name_key = "levels." + std::to_string(level) + ".name";
            if (blackboard.has(name_key)) {
                storage.get_component<Text>(e)->get().content =
                    "Level " + std::to_string(level) + ": " +
                    blackboard.get<std::string>(name_key);
            } else {
                storage.get_component<Text>(e)->get().content =
                    "Level " + std::to_string(level);
            }
        }
    }

    // --- Game state overlay ---
    if (blackboard.has("entity.id.hud_game_state")) {
        Entity e = blackboard.get<Entity>("entity.id.hud_game_state");
        if (storage.has_component<Text>(e)) {
            std::string state = blackboard.get_or<std::string>(
                "game.state", std::string("playing"));
            if (state == "level_complete") {
                storage.get_component<Text>(e)->get().content = "LEVEL COMPLETE!";
            } else if (state == "victory") {
                storage.get_component<Text>(e)->get().content = "YOU WIN!";
            } else if (state == "game_over") {
                storage.get_component<Text>(e)->get().content = "GAME OVER";
            } else {
                storage.get_component<Text>(e)->get().content = "";
            }
        }
    }
}