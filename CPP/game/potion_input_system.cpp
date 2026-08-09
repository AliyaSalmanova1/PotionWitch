#include "game/potion_input_system.hpp"

#include "engine/ecs/components.hpp"
#include "game/potion_witch_components.hpp"

#include <algorithm>
#include <string>

namespace {
bool contains(const Position& position, const Size& size, double x, double y) {
    return x >= position.x && x <= position.x + size.width &&
           y >= position.y && y <= position.y + size.height;
}

bool was_clicked(ComponentStorage& storage, Entity entity, double mouse_x, double mouse_y) {
    auto position = storage.get_component<Position>(entity);
    auto size = storage.get_component<Size>(entity);
    return position.has_value() && size.has_value() &&
           contains(position->get(), size->get(), mouse_x, mouse_y);
}

Entity find_cauldron(ComponentStorage& storage) {
    auto entities = storage.entities_with_component<PotionCauldron>();
    return entities.empty() ? POTION_NO_ENTITY : entities.front();
}
}  // namespace

void PotionInputSystem::update(ComponentStorage& storage, const Blackboard& blackboard) const {
    if (blackboard.get_or<std::string>("potion_witch.state", "title") != "playing" ||
        !blackboard.get_or<bool>("mouse.clicked", false)) {
        return;
    }

    const Entity cauldron_entity = find_cauldron(storage);
    if (cauldron_entity == POTION_NO_ENTITY) return;
    auto cauldron = storage.get_component<PotionCauldron>(cauldron_entity);
    if (!cauldron.has_value()) return;

    const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
    const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);

    // Action buttons have priority over cards beneath them.
    for (Entity entity : storage.entities_with_component<PotionActionButton>()) {
        if (!was_clicked(storage, entity, mouse_x, mouse_y)) continue;

        const PotionAction action = storage.get_component<PotionActionButton>(entity)->get().action;
        if (action == PotionAction::Clear) {
            cauldron->get().selected_ingredients.clear();
            cauldron->get().status = "Cauldron cleared.";
        } else {
            cauldron->get().brew_requested = true;
        }
        return;
    }

    // A visible fairy or its visible request card selects that request for the player.
    for (Entity entity : storage.entities_with_component<PotionRequest>()) {
        auto request = storage.get_component<PotionRequest>(entity);
        if (!request.has_value() || !request->get().active ||
            !storage.has_component<Color>(entity)) {
            continue;
        }

        const PotionRequest& value = request->get();
        const bool clicked_card = was_clicked(storage, entity, mouse_x, mouse_y);
        const bool clicked_fairy = value.fairy != POTION_NO_ENTITY &&
            storage.has_component<Images>(value.fairy) &&
            was_clicked(storage, value.fairy, mouse_x, mouse_y);
        if (!clicked_card && !clicked_fairy) continue;

        cauldron->get().highlighted_request = entity;
        cauldron->get().status = value.potion_name + " highlighted.";
        return;
    }

    for (Entity entity : storage.entities_with_component<PotionIngredient>()) {
        if (!was_clicked(storage, entity, mouse_x, mouse_y)) continue;

        auto ingredient = storage.get_component<PotionIngredient>(entity);
        if (!ingredient.has_value()) continue;
        auto& selected = cauldron->get().selected_ingredients;
        const auto existing = std::find(selected.begin(), selected.end(), entity);

        if (existing != selected.end()) {
            selected.erase(existing);
            cauldron->get().status = ingredient->get().name + " removed.";
        } else if (ingredient->get().stock <= 0) {
            cauldron->get().status = "There is no " + ingredient->get().name + " left.";
        } else if (selected.size() == 2) {
            cauldron->get().status = "The cauldron can hold two ingredients.";
        } else {
            selected.push_back(entity);
            cauldron->get().status = ingredient->get().name + " added to the cauldron.";
        }
        return;
    }
}
