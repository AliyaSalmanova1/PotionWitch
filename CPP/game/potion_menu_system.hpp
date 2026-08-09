#ifndef POTION_MENU_SYSTEM_HPP
#define POTION_MENU_SYSTEM_HPP

#include "engine/ecs/blackboard.hpp"
#include "engine/ecs/component_storage.hpp"

#include <string>
#include <utility>
#include <vector>

/**
 * Entity references for the title, instructions, and credits screens. The
 * visual state remains in ECS components; this is immutable scene wiring that
 * lets PotionMenuSystem operate without main.cpp owning menu behavior.
 */
struct PotionMenuEntities {
    Entity title_overlay = POTION_NO_ENTITY;
    Entity title_panel = POTION_NO_ENTITY;
    Entity title_witch = POTION_NO_ENTITY;

    Entity title_name = POTION_NO_ENTITY;
    Entity title_subtitle = POTION_NO_ENTITY;
    Entity title_help = POTION_NO_ENTITY;
    Entity start_button = POTION_NO_ENTITY;
    Entity start_label = POTION_NO_ENTITY;
    Entity instructions_button = POTION_NO_ENTITY;
    Entity instructions_label = POTION_NO_ENTITY;
    Entity credits_button = POTION_NO_ENTITY;
    Entity credits_label = POTION_NO_ENTITY;

    Entity instructions_title = POTION_NO_ENTITY;
    Entity instructions_step_one = POTION_NO_ENTITY;
    Entity instructions_step_two = POTION_NO_ENTITY;
    Entity instructions_step_three = POTION_NO_ENTITY;
    Entity instructions_step_four = POTION_NO_ENTITY;
    Entity instructions_warning = POTION_NO_ENTITY;
    Entity instructions_back_button = POTION_NO_ENTITY;
    Entity instructions_back_label = POTION_NO_ENTITY;

    Entity credits_title = POTION_NO_ENTITY;
    Entity credits_gameplay = POTION_NO_ENTITY;
    Entity credits_art = POTION_NO_ENTITY;
    Entity credits_starter = POTION_NO_ENTITY;
    Entity credits_course = POTION_NO_ENTITY;
    Entity credits_back_button = POTION_NO_ENTITY;
    Entity credits_back_label = POTION_NO_ENTITY;

    std::vector<std::pair<Entity, std::string>> playing_texts;
};

/**
 * Owns title-menu navigation and projects menu state onto menu entities.
 * It reads clicks from the Blackboard and updates only ECS components.
 */
class PotionMenuSystem {
public:
    void configure(PotionMenuEntities entities);
    void update(ComponentStorage& storage, Blackboard& blackboard) const;

private:
    PotionMenuEntities entities_;
    bool configured_ = false;
};

#endif // POTION_MENU_SYSTEM_HPP
