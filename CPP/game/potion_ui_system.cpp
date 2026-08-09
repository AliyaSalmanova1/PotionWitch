#include "game/potion_ui_system.hpp"

#include "engine/ecs/components.hpp"
#include "game/potion_witch_components.hpp"

#include <algorithm>

namespace {
constexpr Color CARD_COLOR {62, 40, 88, 255};
constexpr Color HIGHLIGHT_COLOR {125, 87, 155, 255};

Entity find_cauldron(ComponentStorage& storage) {
    auto entities = storage.entities_with_component<PotionCauldron>();
    return entities.empty() ? POTION_NO_ENTITY : entities.front();
}

void set_text(ComponentStorage& storage, Entity entity, const std::string& content) {
    auto text = storage.get_component<Text>(entity);
    if (text.has_value()) text->get().content = content;
}
}  // namespace

void PotionUiSystem::update(ComponentStorage& storage, const Blackboard& blackboard) const {
    if (blackboard.get_or<std::string>("potion_witch.state", "title") != "playing") {
        return;
    }

    const Entity cauldron_entity = find_cauldron(storage);
    if (cauldron_entity == POTION_NO_ENTITY) return;

    auto cauldron = storage.get_component<PotionCauldron>(cauldron_entity);
    if (!cauldron.has_value()) return;
    const PotionCauldron& state = cauldron->get();

    std::string selected_text = "Selected: ";
    if (state.selected_ingredients.empty()) {
        selected_text += "none";
    } else {
        for (std::size_t i = 0; i < state.selected_ingredients.size(); ++i) {
            if (i > 0) selected_text += " + ";
            auto ingredient = storage.get_component<PotionIngredient>(state.selected_ingredients[i]);
            if (ingredient.has_value()) selected_text += ingredient->get().name;
        }
    }
    set_text(storage, state.selected_label, selected_text);
    set_text(storage, state.status_label, state.status);

    for (std::size_t i = 0; i < state.selected_icons.size(); ++i) {
        const Entity icon = state.selected_icons[i];
        if (icon == POTION_NO_ENTITY) continue;
        if (i >= state.selected_ingredients.size()) {
            storage.remove_component<Images>(icon);
            continue;
        }

        auto ingredient = storage.get_component<PotionIngredient>(state.selected_ingredients[i]);
        if (ingredient.has_value()) {
            storage.add_component<Images>(icon, Images{{ingredient->get().image_filename}, 0});
        }
    }

    for (Entity entity : storage.entities_with_component<PotionIngredient>()) {
        auto ingredient = storage.get_component<PotionIngredient>(entity);
        if (!ingredient.has_value()) continue;

        set_text(storage, ingredient->get().count_label,
                 "x" + std::to_string(ingredient->get().stock));
        auto color = storage.get_component<Color>(entity);
        if (color.has_value()) {
            const bool selected = std::find(state.selected_ingredients.begin(),
                                            state.selected_ingredients.end(), entity) !=
                                  state.selected_ingredients.end();
            color->get() = selected ? HIGHLIGHT_COLOR : CARD_COLOR;
        }
    }

    for (Entity entity : storage.entities_with_component<PotionRequest>()) {
        auto request = storage.get_component<PotionRequest>(entity);
        if (!request.has_value()) continue;

        if (request->get().active) {
            set_text(storage, request->get().request_label,
                     request->get().completed ? "received" : "needs");
        }
        auto color = storage.get_component<Color>(entity);
        if (color.has_value()) {
            color->get() = entity == state.highlighted_request
                ? HIGHLIGHT_COLOR
                : CARD_COLOR;
        }
    }
}
