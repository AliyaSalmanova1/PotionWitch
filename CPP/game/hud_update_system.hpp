/**
 * HudUpdateSystem - Game-level system for updating HUD text from Blackboard
 *
 * Reads game.score, game.moves_remaining, game.level, game.state, and the
 * level name from the Blackboard, formats them into display strings, and
 * writes the results to the Text component on the corresponding HUD entities
 * (hud_score, hud_moves, hud_level_name, hud_game_state).
 *
 * Entity lookup uses Blackboard keys: entity.id.hud_score, entity.id.hud_moves,
 * entity.id.hud_level_name, entity.id.hud_game_state (set by gamedata_loader).
 *
 * Runs every frame regardless of game state so the game-state overlay updates
 * even when simulation is paused.
 *
 * Reads: Blackboard (game.score, game.moves_remaining, game.level, game.state,
 *        levels.<N>.name, entity IDs)
 * Writes: Text.content on HUD entities
 */

#ifndef HUD_UPDATE_SYSTEM_HPP
#define HUD_UPDATE_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

class HudUpdateSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard);
};

#endif // HUD_UPDATE_SYSTEM_HPP
