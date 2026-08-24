#include "game/potion_brewing_system.hpp"

#include "engine/ecs/components.hpp"

#include <algorithm>

namespace {
Entity find_cauldron(ComponentStorage& storage) {
    auto entities = storage.entities_with_component<PotionCauldron>();
    return entities.empty() ? POTION_NO_ENTITY : entities.front();
}

bool is_active_request(ComponentStorage& storage, Entity entity) {
    auto request = storage.get_component<PotionRequest>(entity);
    return request.has_value() && request->get().active &&
           storage.has_component<Color>(entity);
}

bool selected_pair_matches(const PotionCauldron& cauldron,
                           const std::array<Entity, 2>& option) {
    if (cauldron.selected_ingredients.size() != 2) return false;
    const Entity first = cauldron.selected_ingredients[0];
    const Entity second = cauldron.selected_ingredients[1];
    return (first == option[0] && second == option[1]) ||
           (first == option[1] && second == option[0]);
}

bool request_matches_selected_pair(const PotionRequest& request,
                                   const PotionCauldron& cauldron) {
    return std::any_of(request.recipe_options.begin(), request.recipe_options.end(),
        [&cauldron](const std::array<Entity, 2>& option) {
            return selected_pair_matches(cauldron, option);
        });
}

bool request_can_still_be_made(ComponentStorage& storage, const PotionRequest& request) {
    return std::any_of(request.recipe_options.begin(), request.recipe_options.end(),
        [&storage](const std::array<Entity, 2>& option) {
            auto first = storage.get_component<PotionIngredient>(option[0]);
            auto second = storage.get_component<PotionIngredient>(option[1]);
            return first.has_value() && second.has_value() &&
                   first->get().stock > 0 && second->get().stock > 0;
        });
}
}  // namespace

PotionBrewOutcome PotionBrewingSystem::update(ComponentStorage& storage) const {
    const Entity cauldron_entity = find_cauldron(storage);
    if (cauldron_entity == POTION_NO_ENTITY) return PotionBrewOutcome::None;

    auto cauldron = storage.get_component<PotionCauldron>(cauldron_entity);
    if (!cauldron.has_value() || !cauldron->get().brew_requested) {
        return PotionBrewOutcome::None;
    }

    PotionCauldron& state = cauldron->get();
    state.brew_requested = false;
    if (state.selected_ingredients.empty()) {
        state.status = "Choose ingredients before brewing.";
        return PotionBrewOutcome::None;
    }

    std::vector<Entity> matching_requests;
    for (Entity entity : storage.entities_with_component<PotionRequest>()) {
        if (!is_active_request(storage, entity)) continue;
        auto request = storage.get_component<PotionRequest>(entity);
        if (request->get().completed) continue;

        if (request_matches_selected_pair(request->get(), state)) {
            matching_requests.push_back(entity);
        }
    }

    // A recipe must identify exactly one visible card. Never guess when game
    // data assigns the same ingredient pair to multiple requests: doing so can
    // only mark an arbitrary card as received.
    Entity brewed_request = POTION_NO_ENTITY;
    if (matching_requests.size() == 1) {
        brewed_request = matching_requests.front();
    } else if (matching_requests.size() > 1) {
        state.status = "Those ingredients match multiple requests. Choose a different recipe.";
        return PotionBrewOutcome::None;
    }

    if (brewed_request == POTION_NO_ENTITY) {
        bool already_completed = false;
        for (Entity entity : storage.entities_with_component<PotionRequest>()) {
            if (!is_active_request(storage, entity)) continue;
            auto request = storage.get_component<PotionRequest>(entity);
            if (!request->get().completed) continue;
            already_completed = request_matches_selected_pair(request->get(), state);
            if (already_completed) break;
        }
        state.status = already_completed
            ? "That fairy already has their potion."
            : "Those ingredients do not match a request.";
        return PotionBrewOutcome::None;
    }

    PotionRequest& request = storage.get_component<PotionRequest>(brewed_request)->get();
    request.completed = true;
    state.status = request.potion_name + " brewed!";

    for (Entity ingredient_entity : state.selected_ingredients) {
        auto ingredient = storage.get_component<PotionIngredient>(ingredient_entity);
        if (ingredient.has_value()) {
            --ingredient->get().stock;
        }
    }
    state.selected_ingredients.clear();
    state.highlighted_request = POTION_NO_ENTITY;

    bool all_complete = true;
    bool a_required_recipe_is_impossible = false;
    for (Entity entity : storage.entities_with_component<PotionRequest>()) {
        if (!is_active_request(storage, entity)) continue;
        const PotionRequest& remaining = storage.get_component<PotionRequest>(entity)->get();
        all_complete = all_complete && remaining.completed;
        if (!remaining.completed && !request_can_still_be_made(storage, remaining)) {
            a_required_recipe_is_impossible = true;
        }
    }

    if (a_required_recipe_is_impossible) return PotionBrewOutcome::Lose;
    if (!all_complete) return PotionBrewOutcome::None;

    auto days = storage.entities_with_component<PotionDayState>();
    if (!days.empty() && storage.get_component<PotionDayState>(days.front())->get().current_day >= 2) {
        return PotionBrewOutcome::Win;
    }
    return PotionBrewOutcome::DayComplete;
}
