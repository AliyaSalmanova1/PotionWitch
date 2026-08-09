#include <catch2/catch_test_macros.hpp>

#include "engine/ecs/blackboard.hpp"
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/entity_manager.hpp"
#include "game/potion_ui_system.hpp"

TEST_CASE("PotionUiSystem does not restore gameplay text above overlays", "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    Blackboard blackboard;

    const Entity selected_label = entities.create_entity();
    storage.add_component<Text>(selected_label, Text{"", "default.ttf", 14.0f});
    const Entity status_label = entities.create_entity();
    storage.add_component<Text>(status_label, Text{"", "default.ttf", 14.0f});
    const Entity request_label = entities.create_entity();
    storage.add_component<Text>(request_label, Text{"", "default.ttf", 14.0f});

    const Entity request_card = entities.create_entity();
    storage.add_component<Color>(request_card, Color{62, 40, 88, 255});
    storage.add_component<PotionRequest>(request_card, PotionRequest{
        0, POTION_NO_ENTITY, request_label, "Love Potion", {}, true, false
    });

    const Entity controller = entities.create_entity();
    storage.add_component<PotionCauldron>(controller, PotionCauldron{
        {}, selected_label, status_label, {POTION_NO_ENTITY, POTION_NO_ENTITY},
        POTION_NO_ENTITY, "Pick up to two ingredients.", false
    });

    PotionUiSystem system;
    blackboard.set<std::string>("potion_witch.state", "title");
    system.update(storage, blackboard);

    CHECK(storage.get_component<Text>(selected_label)->get().content.empty());
    CHECK(storage.get_component<Text>(status_label)->get().content.empty());
    CHECK(storage.get_component<Text>(request_label)->get().content.empty());

    blackboard.set<std::string>("potion_witch.state", "playing");
    system.update(storage, blackboard);

    CHECK(storage.get_component<Text>(selected_label)->get().content == "Selected: none");
    CHECK(storage.get_component<Text>(status_label)->get().content == "Pick up to two ingredients.");
    CHECK(storage.get_component<Text>(request_label)->get().content == "needs");
}
