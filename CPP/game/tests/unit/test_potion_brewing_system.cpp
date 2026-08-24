#include <catch2/catch_test_macros.hpp>

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "game/potion_brewing_system.hpp"

namespace {
Entity add_ingredient(EntityManager& entities, ComponentStorage& storage,
                      const std::string& name, int stock) {
    const Entity entity = entities.create_entity();
    storage.add_component<PotionIngredient>(entity, PotionIngredient{name, name + ".png", stock});
    return entity;
}

Entity add_request(EntityManager& entities, ComponentStorage& storage,
                   std::string potion_name, std::vector<std::array<Entity, 2>> recipes) {
    const Entity entity = entities.create_entity();
    storage.add_component<Color>(entity, Color{62, 40, 88, 255});
    storage.add_component<PotionRequest>(entity, PotionRequest{
        0, POTION_NO_ENTITY, POTION_NO_ENTITY, std::move(potion_name),
        std::move(recipes), true, false
    });
    return entity;
}

Entity add_controller(EntityManager& entities, ComponentStorage& storage,
                      std::vector<Entity> selected, int day = 0,
                      Entity highlighted_request = POTION_NO_ENTITY) {
    const Entity entity = entities.create_entity();
    storage.add_component<PotionCauldron>(entity, PotionCauldron{
        std::move(selected), POTION_NO_ENTITY, POTION_NO_ENTITY,
        {POTION_NO_ENTITY, POTION_NO_ENTITY}, highlighted_request, "", true
    });
    storage.add_component<PotionDayState>(entity, PotionDayState{day, 0, 0});
    return entity;
}
}  // namespace

TEST_CASE("PotionBrewingSystem completes an active request", "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    const Entity rose = add_ingredient(entities, storage, "Rose Petal", 1);
    const Entity honey = add_ingredient(entities, storage, "Honey", 1);
    const Entity request = add_request(entities, storage, "Love Potion", {{rose, honey}});
    const Entity controller = add_controller(entities, storage, {rose, honey});

    PotionBrewingSystem system;
    CHECK(system.update(storage) == PotionBrewOutcome::DayComplete);
    CHECK(storage.get_component<PotionRequest>(request)->get().completed);
    CHECK(storage.get_component<PotionIngredient>(rose)->get().stock == 0);
    CHECK(storage.get_component<PotionIngredient>(honey)->get().stock == 0);
    CHECK(storage.get_component<PotionCauldron>(controller)->get().selected_ingredients.empty());
}

TEST_CASE("PotionBrewingSystem never marks an arbitrary request when recipes overlap",
          "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    const Entity rose = add_ingredient(entities, storage, "Rose Petal", 2);
    const Entity honey = add_ingredient(entities, storage, "Honey", 2);
    const Entity first_request = add_request(entities, storage, "First Potion", {{rose, honey}});
    const Entity highlighted_request = add_request(entities, storage, "Second Potion", {{rose, honey}});
    add_controller(entities, storage, {rose, honey}, 0, highlighted_request);

    PotionBrewingSystem system;
    CHECK(system.update(storage) == PotionBrewOutcome::None);
    CHECK_FALSE(storage.get_component<PotionRequest>(first_request)->get().completed);
    CHECK_FALSE(storage.get_component<PotionRequest>(highlighted_request)->get().completed);
}

TEST_CASE("PotionBrewingSystem still completes a uniquely matching request when the "
          "highlighted card is stale", "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    const Entity rose = add_ingredient(entities, storage, "Rose Petal", 1);
    const Entity honey = add_ingredient(entities, storage, "Honey", 1);
    const Entity moonwater = add_ingredient(entities, storage, "Moonwater", 1);
    const Entity mirrorleaf = add_ingredient(entities, storage, "Mirrorleaf", 1);
    // The player previously highlighted this card (or pressed Clear, which
    // does not reset the highlight), but its recipe has nothing to do with
    // the ingredients actually selected below.
    const Entity stale_highlighted = add_request(entities, storage, "Unrelated Potion",
                                                 {{moonwater, mirrorleaf}});
    const Entity intended_request = add_request(entities, storage, "Love Potion", {{rose, honey}});
    add_controller(entities, storage, {rose, honey}, 0, stale_highlighted);

    PotionBrewingSystem system;
    // The unrelated card remains active and its recipe is still makeable, so
    // the day is not complete yet — but the correct card must be the one
    // marked "received", not the stale highlight.
    CHECK(system.update(storage) == PotionBrewOutcome::None);
    CHECK(storage.get_component<PotionRequest>(intended_request)->get().completed);
    CHECK_FALSE(storage.get_component<PotionRequest>(stale_highlighted)->get().completed);
}

TEST_CASE("PotionBrewingSystem reports loss when another active recipe becomes impossible", "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    const Entity rose = add_ingredient(entities, storage, "Rose Petal", 1);
    const Entity honey = add_ingredient(entities, storage, "Honey", 1);
    const Entity moonwater = add_ingredient(entities, storage, "Moonwater", 1);
    add_request(entities, storage, "Love Potion", {{rose, honey}});
    const Entity truth = add_request(entities, storage, "Truth Potion", {{honey, moonwater}});
    add_controller(entities, storage, {rose, honey});

    PotionBrewingSystem system;
    CHECK(system.update(storage) == PotionBrewOutcome::Lose);
    CHECK_FALSE(storage.get_component<PotionRequest>(truth)->get().completed);
}
