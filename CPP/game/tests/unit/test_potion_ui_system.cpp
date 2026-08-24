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

TEST_CASE("PotionUiSystem lightens ingredient cards on hover", "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    Blackboard blackboard;

    const Entity selected_label = entities.create_entity();
    storage.add_component<Text>(selected_label, Text{"", "default.ttf", 14.0f});
    const Entity status_label = entities.create_entity();
    storage.add_component<Text>(status_label, Text{"", "default.ttf", 14.0f});
    const Entity count_label = entities.create_entity();
    storage.add_component<Text>(count_label, Text{"", "default.ttf", 14.0f});

    const Entity ingredient = entities.create_entity();
    storage.add_component<Position>(ingredient, Position{100.0f, 100.0f});
    storage.add_component<Size>(ingredient, Size{80.0f, 40.0f});
    storage.add_component<Color>(ingredient, Color{62, 40, 88, 255});
    storage.add_component<PotionIngredient>(ingredient,
        PotionIngredient{"Honey", "Honey.png", 1, count_label});

    const Entity controller = entities.create_entity();
    storage.add_component<PotionCauldron>(controller, PotionCauldron{
        {}, selected_label, status_label, {POTION_NO_ENTITY, POTION_NO_ENTITY},
        POTION_NO_ENTITY, "", false
    });

    blackboard.set<std::string>("potion_witch.state", "playing");
    blackboard.set("mouse.x", 120.0);
    blackboard.set("mouse.y", 120.0);
    PotionUiSystem{}.update(storage, blackboard);

    const Color& color = storage.get_component<Color>(ingredient)->get();
    CHECK(color.r == 88);
    CHECK(color.g == 66);
    CHECK(color.b == 114);
}

TEST_CASE("PotionUiSystem lightens a request card when its fairy is hovered",
          "[potion_witch]") {
    EntityManager entities;
    ComponentStorage storage;
    Blackboard blackboard;

    const Entity selected_label = entities.create_entity();
    storage.add_component<Text>(selected_label, Text{"", "default.ttf", 14.0f});
    const Entity status_label = entities.create_entity();
    storage.add_component<Text>(status_label, Text{"", "default.ttf", 14.0f});
    const Entity request_label = entities.create_entity();
    storage.add_component<Text>(request_label, Text{"", "default.ttf", 14.0f});

    const Entity fairy = entities.create_entity();
    storage.add_component<Position>(fairy, Position{100.0f, 200.0f});
    storage.add_component<Size>(fairy, Size{60.0f, 60.0f});
    storage.add_component<Images>(fairy, Images{{"fairy.png"}, 0});

    const Entity request_card = entities.create_entity();
    storage.add_component<Position>(request_card, Position{300.0f, 80.0f});
    storage.add_component<Size>(request_card, Size{120.0f, 180.0f});
    storage.add_component<Color>(request_card, Color{62, 40, 88, 255});
    storage.add_component<PotionRequest>(request_card, PotionRequest{
        0, fairy, request_label, "Truth Potion", {}, true, false
    });

    const Entity controller = entities.create_entity();
    storage.add_component<PotionCauldron>(controller, PotionCauldron{
        {}, selected_label, status_label, {POTION_NO_ENTITY, POTION_NO_ENTITY},
        POTION_NO_ENTITY, "", false
    });

    blackboard.set<std::string>("potion_witch.state", "playing");
    blackboard.set("mouse.x", 130.0);
    blackboard.set("mouse.y", 230.0);
    PotionUiSystem{}.update(storage, blackboard);

    const Color& color = storage.get_component<Color>(request_card)->get();
    CHECK(color.r == 88);
    CHECK(color.g == 66);
    CHECK(color.b == 114);
}
