#ifndef POTION_UI_SYSTEM_HPP
#define POTION_UI_SYSTEM_HPP

#include "engine/ecs/blackboard.hpp"
#include "engine/ecs/component_storage.hpp"

/**
 * Projects Potion Witch domain components into existing ECS presentation
 * components while the game is in its playing state. Keeping this system
 * inactive during title and result overlays prevents it from restoring hidden
 * gameplay labels above those HUD overlays.
 */
class PotionUiSystem {
public:
    void update(ComponentStorage& storage, const Blackboard& blackboard) const;
};

#endif // POTION_UI_SYSTEM_HPP
