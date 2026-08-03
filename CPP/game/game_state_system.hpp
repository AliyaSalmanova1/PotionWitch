#ifndef GAME_STATE_SYSTEM_HPP
#define GAME_STATE_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * GameStateSystem
 *
 * Tracks level progression, move counting, color-based objectives, and
 * game state transitions (playing, level_complete, game_over).
 *
 * init_level: reads level config from Blackboard, writes initial game state.
 * update: per-frame processing — detects moves via DestroyRequest+BlockType
 *         scan, tracks objectives, transitions state.
 *
 * Runs after BoardUpdateSystem and before destroy_marked_entities so it can
 * observe entities marked for destruction (DestroyRequest + BlockType).
 *
 * No SDL dependency — fully testable without SDL initialization.
 */
class GameStateSystem {
public:
    void init_level(int level_number, Blackboard& blackboard);
    void update(ComponentStorage& storage, Blackboard& blackboard);
};

#endif // GAME_STATE_SYSTEM_HPP
