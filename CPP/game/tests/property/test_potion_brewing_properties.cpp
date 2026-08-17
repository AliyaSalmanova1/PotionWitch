/**
 * Property-based tests for PotionBrewingSystem.
 *
 * The brewed request must complete and consume exactly one of each selected
 * ingredient, regardless of the selection order or positive initial stock.
 */

#include <array>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>

#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "game/potion_brewing_system.hpp"

constexpr int NUM_OUTER_TESTS = 10;
constexpr int NUM_INNER_TESTS = 5;

namespace {
Entity add_ingredient(EntityManager& entities, ComponentStorage& storage,
                      const std::string& name, int stock) {
    const Entity entity = entities.create_entity();
    storage.add_component<PotionIngredient>(entity, PotionIngredient{name, name + ".png", stock});
    return entity;
}

Entity add_request(EntityManager& entities, ComponentStorage& storage,
                   const std::array<Entity, 2>& recipe) {
    const Entity entity = entities.create_entity();
    storage.add_component<Color>(entity, Color{62, 40, 88, 255});
    storage.add_component<PotionRequest>(entity, PotionRequest{
        0, POTION_NO_ENTITY, POTION_NO_ENTITY, "Test Potion", {recipe}, true, false
    });
    return entity;
}

void add_cauldron(EntityManager& entities, ComponentStorage& storage,
                  const std::vector<Entity>& selected) {
    const Entity entity = entities.create_entity();
    storage.add_component<PotionCauldron>(entity, PotionCauldron{
        selected, POTION_NO_ENTITY, POTION_NO_ENTITY,
        {POTION_NO_ENTITY, POTION_NO_ENTITY}, POTION_NO_ENTITY, "", true
    });
    storage.add_component<PotionDayState>(entity, PotionDayState{0, 0, 0});
}
}  // namespace

TEST_CASE("PotionBrewingSystem consumes a valid selected pair exactly once",
          "[potion_witch][property]") {
    const int initial_stock = GENERATE(take(NUM_OUTER_TESTS, random(1, 20)));
    const bool reverse_selection = GENERATE(take(NUM_INNER_TESTS, random(0, 1))) != 0;

    EntityManager entities;
    ComponentStorage storage;
    const Entity rose = add_ingredient(entities, storage, "Rose Petal", initial_stock);
    const Entity honey = add_ingredient(entities, storage, "Honey", initial_stock);
    const Entity request = add_request(entities, storage, {rose, honey});
    add_cauldron(entities, storage, reverse_selection
        ? std::vector<Entity>{honey, rose}
        : std::vector<Entity>{rose, honey});

    PotionBrewingSystem system;
    REQUIRE(system.update(storage) == PotionBrewOutcome::DayComplete);

    CHECK(storage.get_component<PotionRequest>(request)->get().completed);
    CHECK(storage.get_component<PotionIngredient>(rose)->get().stock == initial_stock - 1);
    CHECK(storage.get_component<PotionIngredient>(honey)->get().stock == initial_stock - 1);

    const Entity cauldron = storage.entities_with_component<PotionCauldron>().front();
    CHECK(storage.get_component<PotionCauldron>(cauldron)->get().selected_ingredients.empty());
}
