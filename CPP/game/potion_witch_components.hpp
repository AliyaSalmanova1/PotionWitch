#ifndef POTION_WITCH_COMPONENTS_HPP
#define POTION_WITCH_COMPONENTS_HPP

#include "engine/ecs/components.hpp"

// Potion Witch components live in the engine's central component registry so
// ComponentStorage can own them like the existing Gem Crush components.

enum class PotionBrewOutcome {
    None,
    DayComplete,
    Win,
    Lose
};

#endif // POTION_WITCH_COMPONENTS_HPP
