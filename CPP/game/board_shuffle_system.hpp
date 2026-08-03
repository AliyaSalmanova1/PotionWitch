#ifndef BOARD_SHUFFLE_SYSTEM_HPP
#define BOARD_SHUFFLE_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"

/**
 * BoardShuffleSystem
 *
 * Detects when the board has settled with no valid matches and performs
 * a shuffle sequence: wiggle warning → random color reassignment →
 * match verification. Operates as a three-state machine (IDLE →
 * WIGGLING → SHUFFLED → IDLE).
 *
 * Pure logic — no SDL dependency. Fully testable without SDL
 * initialization.
 *
 * Reads: Matched, Falling, BlockType, GridPosition, Animation,
 *        SpriteSheet (from ComponentStorage)
 *        delta_time, shuffle.wiggle_seconds, shuffle.frame_duration,
 *        grid.rows, grid.cols, grid.gem_colors, atlas.columns,
 *        game.random_seed (from Blackboard)
 * Writes: BlockType, SpriteSheet, Animation (on ComponentStorage)
 *         shuffle.active (on Blackboard)
 */
class BoardShuffleSystem {
public:
    enum class ShuffleState { IDLE, WIGGLING, SHUFFLED };

    void update(ComponentStorage& storage, Blackboard& blackboard);

    // Accessors for testing
    ShuffleState get_state() const { return state_; }
    float get_wiggle_timer() const { return wiggle_timer_; }

private:
    ShuffleState state_ = ShuffleState::IDLE;
    float wiggle_timer_ = 0.0f;
};

#endif // BOARD_SHUFFLE_SYSTEM_HPP
