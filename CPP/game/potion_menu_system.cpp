#include "game/potion_menu_system.hpp"

#include "engine/ecs/components.hpp"

namespace {
constexpr Color PRIMARY_BUTTON_COLOR {190, 150, 100, 255};
constexpr Color SECONDARY_BUTTON_COLOR {140, 104, 160, 255};
constexpr Color CREDITS_BUTTON_COLOR {99, 72, 128, 255};

void set_text(ComponentStorage& storage, Entity entity, const std::string& content) {
    auto text = storage.get_component<Text>(entity);
    if (text.has_value()) text->get().content = content;
}

void set_color(ComponentStorage& storage, Entity entity, const Color& color) {
    storage.add_component<Color>(entity, color);
}

void hide_color(ComponentStorage& storage, Entity entity) {
    storage.remove_component<Color>(entity);
}

bool was_clicked(ComponentStorage& storage, Entity entity, double mouse_x, double mouse_y) {
    auto position = storage.get_component<Position>(entity);
    auto size = storage.get_component<Size>(entity);
    return position.has_value() && size.has_value() &&
           mouse_x >= position->get().x && mouse_x <= position->get().x + size->get().width &&
           mouse_y >= position->get().y && mouse_y <= position->get().y + size->get().height;
}
}  // namespace

void PotionMenuSystem::configure(PotionMenuEntities entities) {
    entities_ = std::move(entities);
    configured_ = true;
}

void PotionMenuSystem::update(ComponentStorage& storage, Blackboard& blackboard) const {
    if (!configured_ || !blackboard.get_or<bool>("mouse.clicked", false)) return;

    const std::string state = blackboard.get_or<std::string>("potion_witch.state", "title");
    const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
    const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);

    const auto hide_menu_labels = [&]() {
        for (Entity entity : {entities_.title_name, entities_.title_subtitle, entities_.title_help,
                              entities_.start_label, entities_.instructions_label,
                              entities_.credits_label}) {
            set_text(storage, entity, "");
        }
    };
    const auto restore_menu = [&]() {
        blackboard.set<std::string>("potion_witch.state", "title");
        set_color(storage, entities_.start_button, PRIMARY_BUTTON_COLOR);
        set_color(storage, entities_.instructions_button, SECONDARY_BUTTON_COLOR);
        set_color(storage, entities_.credits_button, CREDITS_BUTTON_COLOR);
        storage.add_component<Images>(entities_.title_witch, Images{{"witch.png"}, 0});
        set_text(storage, entities_.title_name, "Potion Witch");
        set_text(storage, entities_.title_subtitle, "Brew potions for waiting fairies");
        set_text(storage, entities_.title_help, "Choose ingredients carefully to help everyone.");
        set_text(storage, entities_.start_label, "Start Game");
        set_text(storage, entities_.instructions_label, "Instructions");
        set_text(storage, entities_.credits_label, "Credits");
    };

    if (state == "title") {
        if (was_clicked(storage, entities_.start_button, mouse_x, mouse_y)) {
            blackboard.set<std::string>("potion_witch.state", "playing");
            hide_color(storage, entities_.title_overlay);
            hide_color(storage, entities_.title_panel);
            hide_color(storage, entities_.start_button);
            hide_color(storage, entities_.instructions_button);
            hide_color(storage, entities_.credits_button);
            storage.remove_component<Images>(entities_.title_witch);
            hide_menu_labels();

            for (const auto& [entity, content] : entities_.playing_texts) {
                set_text(storage, entity, content);
            }
        } else if (was_clicked(storage, entities_.instructions_button, mouse_x, mouse_y)) {
            blackboard.set<std::string>("potion_witch.state", "instructions");
            hide_color(storage, entities_.start_button);
            hide_color(storage, entities_.instructions_button);
            hide_color(storage, entities_.credits_button);
            storage.remove_component<Images>(entities_.title_witch);
            hide_menu_labels();

            set_text(storage, entities_.instructions_title, "How to Play");
            set_text(storage, entities_.instructions_step_one, "1. Read each fairy's potion card.");
            set_text(storage, entities_.instructions_step_two, "2. Select up to two ingredients.");
            set_text(storage, entities_.instructions_step_three, "3. Press Brew to make a potion.");
            set_text(storage, entities_.instructions_step_four, "4. Save enough ingredients for everyone.");
            set_text(storage, entities_.instructions_warning,
                     "A bad choice can make a request impossible.");
            set_color(storage, entities_.instructions_back_button, PRIMARY_BUTTON_COLOR);
            set_text(storage, entities_.instructions_back_label, "Back");
        } else if (was_clicked(storage, entities_.credits_button, mouse_x, mouse_y)) {
            blackboard.set<std::string>("potion_witch.state", "credits");
            hide_color(storage, entities_.start_button);
            hide_color(storage, entities_.instructions_button);
            hide_color(storage, entities_.credits_button);
            storage.remove_component<Images>(entities_.title_witch);
            hide_menu_labels();

            set_text(storage, entities_.credits_title, "Credits");
            set_text(storage, entities_.credits_gameplay, "Gameplay by Aliya Salmanova");
            set_text(storage, entities_.credits_art, "Art Assets made with AI");
            set_text(storage, entities_.credits_starter, "Starter code from Northeastern's");
            set_text(storage, entities_.credits_course, "Building Game Engines Course");
            set_color(storage, entities_.credits_back_button, PRIMARY_BUTTON_COLOR);
            set_text(storage, entities_.credits_back_label, "Back");
        }
    } else if (state == "instructions" &&
               was_clicked(storage, entities_.instructions_back_button, mouse_x, mouse_y)) {
        hide_color(storage, entities_.instructions_back_button);
        for (Entity entity : {entities_.instructions_title, entities_.instructions_step_one,
                              entities_.instructions_step_two, entities_.instructions_step_three,
                              entities_.instructions_step_four, entities_.instructions_warning,
                              entities_.instructions_back_label}) {
            set_text(storage, entity, "");
        }
        restore_menu();
    } else if (state == "credits" &&
               was_clicked(storage, entities_.credits_back_button, mouse_x, mouse_y)) {
        hide_color(storage, entities_.credits_back_button);
        for (Entity entity : {entities_.credits_title, entities_.credits_gameplay,
                              entities_.credits_art, entities_.credits_starter,
                              entities_.credits_course, entities_.credits_back_label}) {
            set_text(storage, entity, "");
        }
        restore_menu();
    } else {
        return;
    }

    // One click changes at most one menu state; never forward it to gameplay.
    blackboard.set("mouse.clicked", false);
}
