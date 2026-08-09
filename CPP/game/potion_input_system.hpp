#ifndef POTION_INPUT_SYSTEM_HPP
#define POTION_INPUT_SYSTEM_HPP

#include "engine/ecs/blackboard.hpp"
#include "engine/ecs/component_storage.hpp"

/**
 * Converts a gameplay mouse click into cauldron, ingredient, or request-card
 * state. It contains no rendering or recipe-resolution logic.
 */
class PotionInputSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard) const;
};

#endif // POTION_INPUT_SYSTEM_HPP
