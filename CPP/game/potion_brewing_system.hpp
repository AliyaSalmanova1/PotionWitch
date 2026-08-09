#ifndef POTION_BREWING_SYSTEM_HPP
#define POTION_BREWING_SYSTEM_HPP

#include "engine/ecs/component_storage.hpp"
#include "game/potion_witch_components.hpp"

/**
 * Resolves cauldron ingredients against active potion requests, changes
 * inventory and request state, and reports a domain-level day/win/loss result.
 */
class PotionBrewingSystem {
public:
    PotionBrewOutcome update(ComponentStorage& storage) const;
};

#endif // POTION_BREWING_SYSTEM_HPP
