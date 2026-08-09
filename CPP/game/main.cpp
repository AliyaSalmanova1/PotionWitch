/**
 * Class-080: Gem Crush — Multi-Frame Animation Shell
 *
 * A complete Match-3 game built on the cumulative engine. The gem match-highlight
 * animation (matched gems wiggle, unmatched gems sit static) is driven by a Lua
 * script — assets/scripts/gem_highlight.lua — run through the engine's ScriptSystem
 * on a dedicated controller entity. Because the engine embeds Lua, this kind of
 * game-tuning logic lives in a hot-editable script instead of a compiled system.
 *
 * World space uses a bottom-left origin: (0,0) is the bottom-left corner,
 * positive X rightward, positive Y upward (Cartesian convention).
 *
 * System execution order:
 *   InputSystem → RotationSystem → MovementSystem → WrapSystem →
 *   CollisionSystem → LifetimeSystem → Match3InputSystem → MatchDetectionSystem →
 *   ScriptSystem (gem_highlight.lua) → BoardShuffleSystem → BoardUpdateSystem →
 *   GameStateSystem → destroy_marked_entities → BlockPhysicsSystem →
 *   BlockSpawnSystem.update → AnimationStateSystem → AnimationSystem →
 *   GridRenderSystem → CameraSystem → RenderSystem → HUDSystem → DebugHUDSystem
 *
 * Controls:
 *   H                 — Toggle HUD visibility
 *   F1                — Toggle debug pause
 *   F2                — Single step (while paused)
 *   F10               — Toggle debug HUD
 *   ESC / Close       — Exit
 *
 * Requirements: 8.1–8.7
 */

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <memory>
#include <iostream>
#include <array>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <unordered_map>
#include <functional>
#include <chrono>
#include <ctime>

#include "engine/ecs/entity_manager.hpp"
#include "engine/ecs/component_storage.hpp"
#include "engine/ecs/blackboard.hpp"
#include "engine/timer.hpp"
#include "engine/resource_manager.hpp"
#include "engine/project_paths.hpp"
#include "engine/ecs/systems/render_system.hpp"
#include "engine/ecs/systems/input_system.hpp"
#include "engine/ecs/systems/movement_system.hpp"
#include "engine/ecs/systems/hud_system.hpp"
#include "engine/ecs/systems/camera_system.hpp"
#include "engine/ecs/systems/camera_control_system.hpp"
#include "engine/ecs/systems/rotation_system.hpp"
#include "engine/ecs/systems/collision_system.hpp"
#include "engine/ecs/systems/brute_force_strategy.hpp"
#include "engine/ecs/systems/wrap_system.hpp"
#include "engine/ecs/systems/lifetime_system.hpp"
#include "engine/ecs/destruction.hpp"
#include "cli_parser.hpp"
#include "script_loader.hpp"
#include "engine/ecs/systems/screenshot_system.hpp"
#include "debug_state.hpp"
#include "engine/ecs/systems/debug_hud_system.hpp"
#include "engine/lua_manager.hpp"
#include "engine/ecs/systems/script_system.hpp"
#include "engine/gamedata_loader.hpp"
#include "grid_render_system.hpp"
#include "block_spawn_system.hpp"
#include "block_physics_system.hpp"
#include "game/match_detection_system.hpp"
#include "match3_input_system.hpp"
#include "board_update_system.hpp"
#include "game_state_system.hpp"
#include "level_flow.hpp"
#include "animation_state_system.hpp"
#include "engine/ecs/systems/animation_system.hpp"
#include "hud_update_system.hpp"
#include "board_shuffle_system.hpp"
#include "potion_witch_components.hpp"
#include "potion_input_system.hpp"
#include "potion_brewing_system.hpp"
#include "potion_ui_system.hpp"
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <nlohmann/json.hpp>

// Debug infrastructure for frame dump/trace
#include "engine/ecs/debug/json_serializer.hpp"
#include "engine/ecs/debug/debug_types.hpp"

/**
 * Custom deleter for SDL_Window
 * Ensures proper cleanup of SDL resources using RAII
 */
struct SDL_WindowDeleter {
    void operator()(SDL_Window* window) const {
        if (window) {
            SDL_DestroyWindow(window);
        }
    }
};

/**
 * Custom deleter for SDL_Renderer
 * Ensures proper cleanup of SDL resources using RAII
 */
struct SDL_RendererDeleter {
    void operator()(SDL_Renderer* renderer) const {
        if (renderer) {
            SDL_DestroyRenderer(renderer);
        }
    }
};

// Type aliases for smart pointers with custom deleters
using SDL_WindowPtr = std::unique_ptr<SDL_Window, SDL_WindowDeleter>;
using SDL_RendererPtr = std::unique_ptr<SDL_Renderer, SDL_RendererDeleter>;

/**
 * Concrete implementation of IBlackboardAccessor for the Blackboard class.
 * Allows JSONSerializer to access blackboard values for frame dump/trace.
 * Read-only interface — the serializer never writes to the blackboard.
 */
class BlackboardAccessor : public engine::debug::IBlackboardAccessor {
public:
    explicit BlackboardAccessor(Blackboard& blackboard) : blackboard_(blackboard) {}

    engine::debug::Value get_value(const std::string& key) const override {
        engine::debug::Value result;

        // Try int
        try {
            int val = blackboard_.get<int>(key);
            result.type = engine::debug::Value::Type::Int;
            result.data = static_cast<int64_t>(val);
            return result;
        } catch (...) {}

        // Try float
        try {
            float val = blackboard_.get<float>(key);
            result.type = engine::debug::Value::Type::Float;
            result.data = static_cast<double>(val);
            return result;
        } catch (...) {}

        // Try double
        try {
            double val = blackboard_.get<double>(key);
            result.type = engine::debug::Value::Type::Float;
            result.data = val;
            return result;
        } catch (...) {}

        // Try bool
        try {
            bool val = blackboard_.get<bool>(key);
            result.type = engine::debug::Value::Type::Bool;
            result.data = val;
            return result;
        } catch (...) {}

        // Try string
        try {
            std::string val = blackboard_.get<std::string>(key);
            result.type = engine::debug::Value::Type::String;
            result.data = val;
            return result;
        } catch (...) {}

        // Try uint64_t (for frame_count)
        try {
            uint64_t val = blackboard_.get<uint64_t>(key);
            result.type = engine::debug::Value::Type::Int;
            result.data = static_cast<int64_t>(val);
            return result;
        } catch (...) {}

        throw std::runtime_error("Blackboard key '" + key + "' not found or unsupported type");
    }

    std::vector<std::string> get_all_keys() const override {
        return blackboard_.get_all_keys();
    }

private:
    Blackboard& blackboard_;
};

// --- Helper functions to reduce Value construction boilerplate ---
inline std::unique_ptr<engine::debug::Value> make_float_value(double v) {
    auto val = std::make_unique<engine::debug::Value>();
    val->type = engine::debug::Value::Type::Float;
    val->data = v;
    return val;
}
inline std::unique_ptr<engine::debug::Value> make_int_value(int64_t v) {
    auto val = std::make_unique<engine::debug::Value>();
    val->type = engine::debug::Value::Type::Int;
    val->data = v;
    return val;
}
inline std::unique_ptr<engine::debug::Value> make_bool_value(bool v) {
    auto val = std::make_unique<engine::debug::Value>();
    val->type = engine::debug::Value::Type::Bool;
    val->data = v;
    return val;
}
inline std::unique_ptr<engine::debug::Value> make_string_value(const std::string& v) {
    auto val = std::make_unique<engine::debug::Value>();
    val->type = engine::debug::Value::Type::String;
    val->data = v;
    return val;
}

// --- ComponentBridge adapter: type-erased component access ---
template<typename T>
class ComponentBridgeAdapter : public engine::debug::IComponentBridge {
public:
    std::optional<std::any> get_as_any(Entity entity, ComponentStorage& cs) const override {
        auto opt = cs.get_component<T>(entity);
        if (!opt.has_value()) return std::nullopt;
        return std::any(opt->get());
    }
    bool has(Entity entity, const ComponentStorage& cs) const override {
        return cs.has_component<T>(entity);
    }
};

// --- PropertyAccessor adapter: component registry ---
class PropertyAccessorAdapter : public engine::debug::IPropertyAccessor {
public:
    template<typename T>
    void register_component(const std::string& name) {
        bridges_.push_back({name, std::make_unique<ComponentBridgeAdapter<T>>()});
    }
    std::vector<std::pair<std::string, const engine::debug::IComponentBridge*>>
    registered_components() const override {
        std::vector<std::pair<std::string, const engine::debug::IComponentBridge*>> result;
        for (const auto& [name, bridge] : bridges_) {
            result.push_back({name, bridge.get()});
        }
        std::sort(result.begin(), result.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        return result;
    }
private:
    std::vector<std::pair<std::string, std::unique_ptr<engine::debug::IComponentBridge>>> bridges_;
};

// --- EntityMapper adapter ---
class EntityMapperAdapter : public engine::debug::IEntityMapper {
public:
    void map(int logical_id, Entity actual_id) {
        mapping_[logical_id] = actual_id;
    }
    std::vector<int> get_logical_ids() const override {
        std::vector<int> ids;
        for (const auto& [lid, _] : mapping_) ids.push_back(lid);
        return ids;
    }
    Entity get_actual_id(int logical_id) const override {
        return mapping_.at(logical_id);
    }
private:
    std::unordered_map<int, Entity> mapping_;
};

// --- TypeIntrospector adapter: type metadata and value conversion ---
class TypeIntrospectorAdapter : public engine::debug::ITypeIntrospector {
public:
    using ValueConverter = std::function<engine::debug::Value(const std::any&)>;

    void register_struct(const std::string& name,
                         std::vector<engine::debug::FieldInfo> fields,
                         ValueConverter converter) {
        engine::debug::TypeInfo info;
        info.name = name;
        info.kind = engine::debug::TypeInfo::Kind::Struct;
        info.fields = std::move(fields);
        types_[name] = std::move(info);
        converters_[name] = std::move(converter);
    }

    bool has_type(const std::string& type_name) const override {
        return types_.count(type_name) > 0;
    }
    const engine::debug::TypeInfo& get_type(const std::string& type_name) const override {
        return types_.at(type_name);
    }
    engine::debug::Value cpp_to_value(const std::any& cpp_value,
                                       const std::string& type_name) const override {
        return converters_.at(type_name)(cpp_value);
    }
private:
    std::unordered_map<std::string, engine::debug::TypeInfo> types_;
    std::unordered_map<std::string, ValueConverter> converters_;
};

// --- Local timestamp helper (replaces JSONSerializer::current_timestamp() which is private) ---
static std::string current_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &time_t_now);
#else
    localtime_r(&time_t_now, &tm_buf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H-%M-%S", &tm_buf);
    return std::string(buf);
}

int main(int argc, char* argv[]) {
    // Parse command-line debug options before any SDL initialization
    auto opts = parse_command_line(argc, argv);
    if (opts.help_requested) return 0;
    if (opts.parse_error) return 1;

    // Load script file if specified (overrides all other options)
    if (!opts.script_file.empty()) {
        std::string script_path = opts.script_file;
        opts = load_script(script_path);
        opts.script_file = script_path;
    }

    // Initialize SDL3 video subsystem
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "Failed to initialize SDL: " << SDL_GetError() << std::endl;
        return 1;
    }

    // Initialize SDL3_ttf for font rendering (required by HUDSystem)
    if (!TTF_Init()) {
        std::cerr << "Failed to initialize SDL_ttf: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    // Create window (800x600)
    SDL_WindowPtr window(
        SDL_CreateWindow(
            "Potion Witch",
            800, 600,
            SDL_WINDOW_RESIZABLE
        )
    );

    if (!window) {
        std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    // Create renderer with hardware acceleration
    SDL_RendererPtr renderer(
        SDL_CreateRenderer(window.get(), nullptr)
    );

    if (!renderer) {
        std::cerr << "Failed to create renderer: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    // === ECS Setup ===

    EntityManager entity_manager;
    ComponentStorage component_storage;
    Blackboard blackboard;

    // Initialize Blackboard with game state
    blackboard.set("hud_visible", true);

    // Grid systems (declared before initial_spawn which needs block_spawn_system)
    GridRenderSystem grid_render_system;
    BlockSpawnSystem block_spawn_system;
    BlockPhysicsSystem block_physics_system;
    MatchDetectionSystem match_detection_system;
    Match3InputSystem match3_input_system;
    BoardUpdateSystem board_update_system;
    GameStateSystem game_state_system;
    AnimationStateSystem animation_state_system;
    AnimationSystem animation_system;
    HudUpdateSystem hud_update_system;
    BoardShuffleSystem board_shuffle_system;
    PotionInputSystem potion_input_system;
    PotionBrewingSystem potion_brewing_system;
    PotionUiSystem potion_ui_system;
    const bool show_match3_board = false;

    // Load entities from GameData.json
    std::string gamedata_path = project_paths::assets_dir() + "/GameData.json";
    load_game_data(gamedata_path, entity_manager, component_storage, blackboard);

    // Read the game-specific UI layout separately so positions can be edited in JSON.
    std::ifstream ui_file(gamedata_path);
    nlohmann::json game_data;
    ui_file >> game_data;
    const auto& potion_witch_ui = game_data.at("potion_witch_ui");
    const auto& potion_witch_card_variations =
        game_data.at("potion_witch_card_variations");
    struct UiRect {
        float x;
        float y;
        float width;
        float height;
    };
    const auto ui_rect = [](const nlohmann::json& data) {
        return UiRect{
            data.at("x").get<float>(),
            data.at("y").get<float>(),
            data.at("width").get<float>(),
            data.at("height").get<float>()
        };
    };

    // --seed: board RNG + fixed timestep (must be set before initial_spawn)
    if (opts.seed.has_value()) {
        blackboard.set<int>("game.random_seed",
                            static_cast<int>(opts.seed.value()));
    }

    if (show_match3_board) {
        block_spawn_system.initial_spawn(entity_manager, component_storage, blackboard);
    }

    // Track text that belongs to the playable screen so it can be hidden by overlays.
    std::vector<std::pair<Entity, std::string>> playing_texts;

    // Build a rectangular border from four simple colored ECS entities.
    auto add_panel_border = [&](float x, float y, float width, float height) {
        constexpr float border_width = 4.0f;
        const Color border_color {190, 150, 100, 255};

        auto add_border_piece = [&](float piece_x, float piece_y,
                                    float piece_width, float piece_height) {
            Entity border = entity_manager.create_entity();
            component_storage.add_component<Position>(border, Position{piece_x, piece_y});
            component_storage.add_component<Size>(border, Size{piece_width, piece_height});
            component_storage.add_component<Color>(border, border_color);
        };

        add_border_piece(x, y, width, border_width);
        add_border_piece(x, y + height - border_width, width, border_width);
        add_border_piece(x, y, border_width, height);
        add_border_piece(x + width - border_width, y, border_width, height);
    };

    // Draw each outer border configured in GameData.json.
    for (const auto& border : potion_witch_ui.at("panel_borders")) {
        const UiRect rect = ui_rect(border);
        add_panel_border(rect.x, rect.y, rect.width, rect.height);
    }

    // Add the fairies and their labels on the left side of the game screen.
    auto add_fairy = [&](const std::string& image_filename, float y) {
        Entity fairy = entity_manager.create_entity();
        component_storage.add_component<Position>(fairy, Position{48.0f, y});
        component_storage.add_component<Size>(fairy, Size{120.0f, 120.0f});
        component_storage.add_component<Images>(fairy, Images{
            std::vector<std::string>{image_filename}, 0
        });
        return fairy;
    };

    Entity first_fairy = add_fairy("MoonFairy.png", 400.0f);
    Entity second_fairy = add_fairy("FlowerFairy.png", 260.0f);
    Entity third_fairy = add_fairy("StarFairy.png", 210.0f);
    Entity fourth_fairy = add_fairy("ApricotFairy.png", 120.0f);
    // The third fairy is used from Day 2 onward, so hide it until a later day is loaded.
    component_storage.remove_component<Images>(third_fairy);
    // The fourth fairy is only used on Day 3, so hide it until that day is loaded.
    component_storage.remove_component<Images>(fourth_fairy);

    auto add_fairy_name = [&](const std::string& name, float y) {
        Entity label = entity_manager.create_entity();
        component_storage.add_component<Text>(label, Text{
            name, "default.ttf", 18.0f, {255, 255, 255, 255}
        });
        component_storage.add_component<ScreenPosition>(label, ScreenPosition{48.0f, y});
        playing_texts.emplace_back(label, name);
        return label;
    };

    Entity moon_fairy_label = add_fairy_name("Moon Fairy", 375.0f);
    Entity flower_fairy_label = add_fairy_name("Flower Fairy", 235.0f);
    Entity third_fairy_label = entity_manager.create_entity();
    component_storage.add_component<Text>(third_fairy_label, Text{
        "", "default.ttf", 18.0f, {255, 255, 255, 255}
    });
    component_storage.add_component<ScreenPosition>(third_fairy_label,
                                                     ScreenPosition{48.0f, 190.0f});
    Entity fourth_fairy_label = entity_manager.create_entity();
    component_storage.add_component<Text>(fourth_fairy_label, Text{
        "", "default.ttf", 18.0f, {255, 255, 255, 255}
    });
    component_storage.add_component<ScreenPosition>(fourth_fairy_label,
                                                     ScreenPosition{48.0f, 110.0f});

    // Reuse these helpers to create the recipe cards and their text labels.
    auto add_recipe_card = [&](float x, float y, float width, float height) {
        Entity card = entity_manager.create_entity();
        component_storage.add_component<Position>(card, Position{x, y});
        component_storage.add_component<Size>(card, Size{width, height});
        component_storage.add_component<Color>(card, Color{62, 40, 88, 255});
        return card;
    };

    auto add_recipe_text = [&](const std::string& text, float x, float y,
                               float font_size, SDL_Color color) {
        Entity label = entity_manager.create_entity();
        component_storage.add_component<Text>(label, Text{
            text, "default.ttf", font_size, color
        });
        component_storage.add_component<ScreenPosition>(label, ScreenPosition{x, y});
        playing_texts.emplace_back(label, text);
        return label;
    };

    // Display each fairy's requested potion recipe in the center panel.
    const auto& first_day_layout = potion_witch_ui.at("fairy_layouts").at(0);
    const UiRect truth_card = ui_rect(first_day_layout.at("first").at("request").at("card"));
    Entity truth_request_label = add_recipe_text("needs", 182.0f, 440.0f, 15.0f,
                                                  {245, 222, 179, 255});
  
    Entity truth_recipe_card = add_recipe_card(truth_card.x, truth_card.y,
                                                truth_card.width, truth_card.height);
    component_storage.add_component<RenderLayer>(truth_recipe_card, RenderLayer{-1});
    Entity truth_potion_label = add_recipe_text("Truth Potion", 292.0f, 425.0f, 20.0f,
                                                 {185, 220, 255, 255});
    Entity truth_recipe_label = add_recipe_text("Mirrorleaf", 292.0f, 400.0f,
                                                 15.0f, {255, 255, 255, 255});
    Entity truth_recipe_second_label = add_recipe_text("Moonwater", 292.0f, 378.0f,
                                                        15.0f, {255, 255, 255, 255});
    Entity truth_recipe_third_label = add_recipe_text("", 292.0f, 356.0f,
                                                       15.0f, {255, 255, 255, 255});

    Entity love_request_label = add_recipe_text("needs", 182.0f, 345.0f, 15.0f,
                                                 {245, 222, 179, 255});

    const UiRect love_card = ui_rect(first_day_layout.at("second").at("request").at("card"));
    Entity love_recipe_card = add_recipe_card(love_card.x, love_card.y,
                                               love_card.width, love_card.height);
    component_storage.add_component<RenderLayer>(love_recipe_card, RenderLayer{-1});
    Entity love_potion_label = add_recipe_text("Love Potion", 292.0f, 330.0f, 20.0f,
                                                {255, 190, 220, 255});
    Entity love_recipe_first_label = add_recipe_text("Rose Petal", 292.0f, 305.0f,
                                                      15.0f, {255, 255, 255, 255});
    Entity love_recipe_second_label = add_recipe_text("Honey or Moonwater", 292.0f, 286.0f,
                                                       15.0f, {255, 255, 255, 255});
    Entity love_recipe_third_label = add_recipe_text("", 292.0f, 264.0f,
                                                      15.0f, {255, 255, 255, 255});

    // Day 2 enables this extra request card for the third fairy.
    const UiRect third_card {0.0f, 0.0f, 0.0f, 0.0f};
    Entity third_recipe_card = entity_manager.create_entity();
    component_storage.add_component<Position>(third_recipe_card, Position{third_card.x, third_card.y});
    component_storage.add_component<Size>(third_recipe_card, Size{third_card.width, third_card.height});
    component_storage.add_component<RenderLayer>(third_recipe_card, RenderLayer{-1});
    auto add_optional_recipe_text = [&](const std::string& text, float x, float y,
                                        float font_size, SDL_Color color) {
        Entity label = entity_manager.create_entity();
        component_storage.add_component<Text>(label, Text{
            text, "default.ttf", font_size, color
        });
        component_storage.add_component<ScreenPosition>(label, ScreenPosition{x, y});
        return label;
    };
    Entity third_request_label = add_optional_recipe_text("", 182.0f, 265.0f, 15.0f,
                                                           {245, 222, 179, 255});
    Entity third_request_arrow = add_optional_recipe_text("", 220.0f, 240.0f, 24.0f,
                                                           {245, 222, 179, 255});
    Entity third_potion_label = add_optional_recipe_text("", 292.0f, 250.0f, 20.0f,
                                                          {230, 210, 255, 255});
    Entity third_recipe_label = add_optional_recipe_text("", 292.0f, 225.0f, 15.0f,
                                                          {255, 255, 255, 255});
    Entity third_recipe_second_label = add_optional_recipe_text("", 292.0f, 205.0f, 15.0f,
                                                                 {255, 255, 255, 255});
    Entity third_recipe_third_label = add_optional_recipe_text("", 292.0f, 183.0f, 15.0f,
                                                                {255, 255, 255, 255});

    // Day 3 enables this fourth request card for its final fairy.
    const UiRect fourth_card {0.0f, 0.0f, 0.0f, 0.0f};
    Entity fourth_recipe_card = entity_manager.create_entity();
    component_storage.add_component<Position>(fourth_recipe_card, Position{fourth_card.x, fourth_card.y});
    component_storage.add_component<Size>(fourth_recipe_card, Size{fourth_card.width, fourth_card.height});
    component_storage.add_component<RenderLayer>(fourth_recipe_card, RenderLayer{-1});
    Entity fourth_request_label = add_optional_recipe_text("", 182.0f, 515.0f, 15.0f,
                                                            {245, 222, 179, 255});
    Entity fourth_request_arrow = add_optional_recipe_text("", 220.0f, 490.0f, 24.0f,
                                                            {245, 222, 179, 255});
    Entity fourth_potion_label = add_optional_recipe_text("", 292.0f, 505.0f, 20.0f,
                                                           {255, 220, 170, 255});
    Entity fourth_recipe_label = add_optional_recipe_text("", 292.0f, 480.0f, 15.0f,
                                                           {255, 255, 255, 255});
    Entity fourth_recipe_second_label = add_optional_recipe_text("", 292.0f, 460.0f, 15.0f,
                                                                  {255, 255, 255, 255});
    Entity fourth_recipe_third_label = add_optional_recipe_text("", 292.0f, 438.0f, 15.0f,
                                                                 {255, 255, 255, 255});

    const UiRect ingredients_panel = ui_rect(potion_witch_ui.at("ingredients_panel"));
    add_recipe_card(ingredients_panel.x, ingredients_panel.y,
                    ingredients_panel.width, ingredients_panel.height);
    const auto& text_positions = potion_witch_ui.at("text_positions");
    add_recipe_text("Ingredients", text_positions.at("ingredients_heading").at("x").get<float>(),
                    text_positions.at("ingredients_heading").at("y").get<float>(),
                    22.0f, {245, 222, 179, 255});

    // Ingredient cards are ECS entities. PotionIngredient owns their gameplay
    // inventory data; Position, Size, Color, and Text remain presentation data.
    auto add_ingredient_card = [&](const nlohmann::json& ingredient_data) {
        const std::string name = ingredient_data.at("name").get<std::string>();
        const std::string image_filename = ingredient_data.at("image").get<std::string>();
        const int stock = ingredient_data.at("stock").get<int>();
        const UiRect card_rect = ui_rect(ingredient_data.at("card"));
        const UiRect icon_rect = ui_rect(ingredient_data.at("icon"));
        const auto& label_position = ingredient_data.at("label");
        const auto& count_position = ingredient_data.at("count");
        Entity card = add_recipe_card(card_rect.x, card_rect.y, card_rect.width, card_rect.height);

        Entity icon = entity_manager.create_entity();
        component_storage.add_component<Position>(icon, Position{icon_rect.x, icon_rect.y});
        component_storage.add_component<Size>(icon, Size{icon_rect.width, icon_rect.height});
        component_storage.add_component<Images>(icon, Images{
            std::vector<std::string>{image_filename}, 0
        });

        add_recipe_text(name, label_position.at("x").get<float>(),
                        label_position.at("y").get<float>(), 15.0f, {255, 255, 255, 255});
        Entity count_label = add_recipe_text("x" + std::to_string(stock),
                                             count_position.at("x").get<float>(),
                                             count_position.at("y").get<float>(),
                                             15.0f, {245, 222, 179, 255});
        component_storage.add_component<PotionIngredient>(card, PotionIngredient{
            name, image_filename, stock, count_label
        });
    };

    for (const auto& ingredient_data : potion_witch_ui.at("ingredients")) {
        add_ingredient_card(ingredient_data);
    }

    // Create the cauldron panel, selection display, and action buttons.
    const UiRect cauldron_panel = ui_rect(potion_witch_ui.at("cauldron_panel"));
    add_recipe_card(cauldron_panel.x, cauldron_panel.y,
                    cauldron_panel.width, cauldron_panel.height);
    add_recipe_text("Cauldron", text_positions.at("cauldron_heading").at("x").get<float>(),
                    text_positions.at("cauldron_heading").at("y").get<float>(),
                    20.0f, {245, 222, 179, 255});

    const UiRect cauldron_rect = ui_rect(potion_witch_ui.at("cauldron"));
    Entity cauldron = entity_manager.create_entity();
    component_storage.add_component<Position>(cauldron, Position{cauldron_rect.x, cauldron_rect.y});
    component_storage.add_component<Size>(cauldron, Size{cauldron_rect.width, cauldron_rect.height});
    component_storage.add_component<Images>(cauldron, Images{
        std::vector<std::string>{"cauldron.png"}, 0
    });

    Entity selected_text = add_recipe_text("Selected: none",
                                           text_positions.at("selected").at("x").get<float>(),
                                           text_positions.at("selected").at("y").get<float>(), 14.0f,
                                           {245, 222, 179, 255});
    Entity status_text = add_recipe_text("Pick up to two ingredients.",
                                         text_positions.at("status").at("x").get<float>(),
                                         text_positions.at("status").at("y").get<float>(), 13.0f,
                                         {220, 210, 230, 255});
    const UiRect clear_button_rect = ui_rect(potion_witch_ui.at("clear_button"));
    Entity clear_button = add_recipe_card(clear_button_rect.x, clear_button_rect.y,
                                          clear_button_rect.width, clear_button_rect.height);
    component_storage.get_component<Color>(clear_button)->get() = Color{140, 104, 160, 255};
    add_recipe_text("Clear", text_positions.at("clear_label").at("x").get<float>(),
                    text_positions.at("clear_label").at("y").get<float>(), 13.0f,
                    {38, 22, 62, 255});
    const UiRect brew_button_rect = ui_rect(potion_witch_ui.at("brew_button"));
    Entity brew_button = add_recipe_card(brew_button_rect.x, brew_button_rect.y,
                                         brew_button_rect.width, brew_button_rect.height);
    component_storage.get_component<Color>(brew_button)->get() = Color{190, 150, 100, 255};
    component_storage.add_component<PotionActionButton>(clear_button,
                                                         PotionActionButton{PotionAction::Clear});
    component_storage.add_component<PotionActionButton>(brew_button,
                                                         PotionActionButton{PotionAction::Brew});
    add_recipe_text("Brew", text_positions.at("brew_label").at("x").get<float>(),
                    text_positions.at("brew_label").at("y").get<float>(), 13.0f,
                    {38, 22, 62, 255});

    std::array<Entity, 2> selected_icon_entities {
        entity_manager.create_entity(), entity_manager.create_entity()
    };
    const UiRect first_selected_icon = ui_rect(potion_witch_ui.at("selected_icons").at(0));
    const UiRect second_selected_icon = ui_rect(potion_witch_ui.at("selected_icons").at(1));
    component_storage.add_component<Position>(selected_icon_entities[0],
                                              Position{first_selected_icon.x, first_selected_icon.y});
    component_storage.add_component<Size>(selected_icon_entities[0],
                                          Size{first_selected_icon.width, first_selected_icon.height});
    component_storage.add_component<Position>(selected_icon_entities[1],
                                              Position{second_selected_icon.x, second_selected_icon.y});
    component_storage.add_component<Size>(selected_icon_entities[1],
                                          Size{second_selected_icon.width, second_selected_icon.height});

    // Each request is attached to its existing card entity. The card keeps its
    // visual components while PotionRequest holds the independent game rules.
    auto add_potion_request = [&](Entity card, int slot, Entity fairy, Entity request_label) {
        component_storage.add_component<PotionRequest>(card, PotionRequest{
            slot, fairy, request_label, "", {}, false, false
        });
    };
    add_potion_request(truth_recipe_card, 0, first_fairy, truth_request_label);
    add_potion_request(love_recipe_card, 1, second_fairy, love_request_label);
    add_potion_request(third_recipe_card, 2, third_fairy, third_request_label);
    add_potion_request(fourth_recipe_card, 3, fourth_fairy, fourth_request_label);

    // A controller entity owns the non-visual, game-wide Potion Witch state.
    Entity potion_controller = entity_manager.create_entity();
    component_storage.add_component<PotionCauldron>(potion_controller, PotionCauldron{
        {}, selected_text, status_text, selected_icon_entities, POTION_NO_ENTITY,
        "Pick up to two ingredients.", false
    });
    component_storage.add_component<PotionDayState>(potion_controller, PotionDayState{});

    // Hide labels loaded from GameData while the title screen is visible.
    auto hide_loaded_text = [&](const std::string& id) {
        const std::string key = "entity.id." + id;
        if (!blackboard.has(key)) return;

        Entity entity = blackboard.get<Entity>(key);
        auto text = component_storage.get_component<Text>(entity);
        if (text.has_value()) {
            playing_texts.emplace_back(entity, text->get().content);
        }
    };

    hide_loaded_text("title");
    hide_loaded_text("day_label");

    // Build the title overlay that is shown before play begins.
    Entity title_overlay = entity_manager.create_entity();
    component_storage.add_component<Position>(title_overlay, Position{0.0f, 0.0f});
    component_storage.add_component<Size>(title_overlay, Size{800.0f, 600.0f});
    component_storage.add_component<Color>(title_overlay, Color{38, 22, 62, 255});

    Entity title_panel = entity_manager.create_entity();
    component_storage.add_component<Position>(title_panel, Position{190.0f, 115.0f});
    component_storage.add_component<Size>(title_panel, Size{420.0f, 330.0f});
    component_storage.add_component<Color>(title_panel, Color{62, 40, 88, 255});

    auto add_title_text = [&](const std::string& text, float x, float y,
                              float font_size, SDL_Color color) {
        Entity label = entity_manager.create_entity();
        component_storage.add_component<Text>(label, Text{
            text, "default.ttf", font_size, color
        });
        component_storage.add_component<ScreenPosition>(label, ScreenPosition{x, y});
        return label;
    };

    Entity title_name = add_title_text("Potion Witch", 225.0f, 385.0f, 40.0f,
                                       {245, 222, 179, 255});
    Entity title_subtitle = add_title_text("Brew potions for waiting fairies", 215.0f, 335.0f,
                                           18.0f, {220, 210, 230, 255});
    Entity title_help = add_title_text("Choose ingredients carefully to help everyone.",
                                       215.0f, 295.0f, 13.0f, {220, 210, 230, 255});

    Entity start_button = entity_manager.create_entity();
    component_storage.add_component<Position>(start_button, Position{310.0f, 205.0f});
    component_storage.add_component<Size>(start_button, Size{180.0f, 52.0f});
    component_storage.add_component<Color>(start_button, Color{190, 150, 100, 255});
    Entity start_label = add_title_text("Start Game", 350.0f, 223.0f, 20.0f,
                                        {38, 22, 62, 255});

    Entity instructions_button = entity_manager.create_entity();
    component_storage.add_component<Position>(instructions_button, Position{310.0f, 162.0f});
    component_storage.add_component<Size>(instructions_button, Size{180.0f, 34.0f});
    component_storage.add_component<Color>(instructions_button, Color{140, 104, 160, 255});
    Entity instructions_label = add_title_text("Instructions", 350.0f, 172.0f, 16.0f,
                                               {245, 222, 179, 255});

    Entity credits_button = entity_manager.create_entity();
    component_storage.add_component<Position>(credits_button, Position{310.0f, 120.0f});
    component_storage.add_component<Size>(credits_button, Size{180.0f, 34.0f});
    component_storage.add_component<Color>(credits_button, Color{99, 72, 128, 255});
    Entity credits_label = add_title_text("Credits", 365.0f, 130.0f, 16.0f,
                                          {245, 222, 179, 255});

    // The instructions view reuses the title overlay and panel, then swaps the
    // menu labels for a short, readable explanation of the potion-puzzle loop.
    Entity instructions_title = add_title_text("How to Play", 300.0f, 385.0f, 32.0f,
                                               {245, 222, 179, 255});
    Entity instructions_step_one = add_title_text("1. Read each fairy's potion card.",
                                                  225.0f, 340.0f, 15.0f,
                                                  {220, 210, 230, 255});
    Entity instructions_step_two = add_title_text("2. Select up to two ingredients.",
                                                  225.0f, 312.0f, 15.0f,
                                                  {220, 210, 230, 255});
    Entity instructions_step_three = add_title_text("3. Press Brew to make a potion.",
                                                    225.0f, 284.0f, 15.0f,
                                                    {220, 210, 230, 255});
    Entity instructions_step_four = add_title_text("4. Save enough ingredients for everyone.",
                                                   225.0f, 256.0f, 15.0f,
                                                   {220, 210, 230, 255});
    Entity instructions_warning = add_title_text("A bad choice can make a request impossible.",
                                                 225.0f, 228.0f, 13.0f,
                                                 {245, 190, 190, 255});
    Entity instructions_back_button = entity_manager.create_entity();
    component_storage.add_component<Position>(instructions_back_button, Position{310.0f, 172.0f});
    component_storage.add_component<Size>(instructions_back_button, Size{180.0f, 38.0f});
    Entity instructions_back_label = add_title_text("Back", 372.0f, 184.0f, 18.0f,
                                                    {38, 22, 62, 255});

    // Credits has its own state so it can return cleanly to the title menu
    // without showing the instructions or gameplay UI underneath it.
    Entity credits_title = add_title_text("Credits", 335.0f, 365.0f, 32.0f,
                                          {245, 222, 179, 255});
    Entity credits_gameplay = add_title_text("Gameplay by Aliya Salmanova", 260.0f, 315.0f,
                                             18.0f, {220, 210, 230, 255});
    Entity credits_art = add_title_text("Art Assets made with AI", 290.0f, 275.0f,
                                        18.0f, {220, 210, 230, 255});
    Entity credits_starter = add_title_text("Starter code from Northeastern's", 245.0f, 235.0f,
                                            16.0f, {220, 210, 230, 255});
    Entity credits_course = add_title_text("Building Game Engines Course", 270.0f, 210.0f,
                                           16.0f, {220, 210, 230, 255});
    Entity credits_back_button = entity_manager.create_entity();
    component_storage.add_component<Position>(credits_back_button, Position{310.0f, 145.0f});
    component_storage.add_component<Size>(credits_back_button, Size{180.0f, 38.0f});
    Entity credits_back_label = add_title_text("Back", 372.0f, 157.0f, 18.0f,
                                               {38, 22, 62, 255});

    for (Entity instructions_text : {instructions_title, instructions_step_one,
                                     instructions_step_two, instructions_step_three,
                                     instructions_step_four, instructions_warning,
                                     instructions_back_label}) {
        component_storage.get_component<Text>(instructions_text)->get().content.clear();
    }
    for (Entity credits_text : {credits_title, credits_gameplay, credits_art,
                                credits_starter, credits_course, credits_back_label}) {
        component_storage.get_component<Text>(credits_text)->get().content.clear();
    }

    // Pre-create the day-result overlay; its text and colors are updated when a day ends.
    Entity day_complete_overlay = entity_manager.create_entity();
    component_storage.add_component<Position>(day_complete_overlay, Position{0.0f, 0.0f});
    component_storage.add_component<Size>(day_complete_overlay, Size{800.0f, 600.0f});

    Entity day_complete_panel = entity_manager.create_entity();
    component_storage.add_component<Position>(day_complete_panel, Position{190.0f, 170.0f});
    component_storage.add_component<Size>(day_complete_panel, Size{420.0f, 250.0f});

    Entity day_complete_title = add_title_text("", 215.0f, 350.0f, 34.0f,
                                               {245, 222, 179, 255});
    Entity day_complete_message = add_title_text("", 215.0f, 295.0f, 18.0f,
                                                 {220, 210, 230, 255});
    Entity day_complete_hint = add_title_text("", 215.0f, 275.0f, 15.0f,
                                              {220, 210, 230, 255});
    Entity next_day_button = entity_manager.create_entity();
    component_storage.add_component<Position>(next_day_button, Position{310.0f, 195.0f});
    component_storage.add_component<Size>(next_day_button, Size{180.0f, 50.0f});
    Entity next_day_label = add_title_text("", 345.0f, 212.0f, 19.0f,
                                           {38, 22, 62, 255});

    // Decorative witch portraits reinforce the game's identity on the title
    // and between-day screens. The day-complete portrait stays hidden until a
    // day is successfully finished.
    Entity title_witch = entity_manager.create_entity();
    component_storage.add_component<Position>(title_witch, Position{510.0f, 285.0f});
    component_storage.add_component<Size>(title_witch, Size{75.0f, 105.0f});
    component_storage.add_component<Images>(title_witch, Images{
        std::vector<std::string>{"witch.png"}, 0
    });

    Entity day_complete_witch = entity_manager.create_entity();
    component_storage.add_component<Position>(day_complete_witch, Position{510.0f, 285.0f});
    component_storage.add_component<Size>(day_complete_witch, Size{75.0f, 105.0f});

    // Pre-create the final win and loss overlays for the end of the game.
    Entity win_overlay = entity_manager.create_entity();
    component_storage.add_component<Position>(win_overlay, Position{0.0f, 0.0f});
    component_storage.add_component<Size>(win_overlay, Size{800.0f, 600.0f});

    Entity win_panel = entity_manager.create_entity();
    component_storage.add_component<Position>(win_panel, Position{175.0f, 155.0f});
    component_storage.add_component<Size>(win_panel, Size{450.0f, 280.0f});

    Entity win_title = add_title_text("", 300.0f, 350.0f, 38.0f,
                                      {245, 222, 179, 255});
    Entity win_message = add_title_text("", 260.0f, 295.0f, 18.0f,
                                        {220, 210, 230, 255});
    Entity win_hint = add_title_text("", 295.0f, 245.0f, 15.0f,
                                     {220, 210, 230, 255});
    Entity play_again_button = entity_manager.create_entity();
    component_storage.add_component<Position>(play_again_button, Position{310.0f, 185.0f});
    component_storage.add_component<Size>(play_again_button, Size{180.0f, 50.0f});
    Entity play_again_label = add_title_text("", 345.0f, 202.0f, 19.0f,
                                             {38, 22, 62, 255});

    Entity lose_overlay = entity_manager.create_entity();
    component_storage.add_component<Position>(lose_overlay, Position{0.0f, 0.0f});
    component_storage.add_component<Size>(lose_overlay, Size{800.0f, 600.0f});

    Entity lose_panel = entity_manager.create_entity();
    component_storage.add_component<Position>(lose_panel, Position{175.0f, 155.0f});
    component_storage.add_component<Size>(lose_panel, Size{450.0f, 280.0f});

    Entity lose_title = add_title_text("", 305.0f, 350.0f, 38.0f,
                                       {245, 190, 190, 255});
    Entity lose_message = add_title_text("", 245.0f, 295.0f, 18.0f,
                                         {220, 210, 230, 255});
    Entity lose_hint = add_title_text("", 275.0f, 245.0f, 15.0f,
                                      {220, 210, 230, 255});

    // Begin on the title screen with gameplay labels hidden behind the overlay.
    for (const auto& [entity, content] : playing_texts) {
        auto text = component_storage.get_component<Text>(entity);
        if (text.has_value()) {
            text->get().content.clear();
        }
    }
    blackboard.set<std::string>("potion_witch.state", "title");

    // Gem-highlight controller: a single scripted entity whose Lua on_update
    // (assets/scripts/gem_highlight.lua) drives the match-highlight animation for
    // every gem. ScriptSystem runs this each frame, just after MatchDetectionSystem.
    Entity highlight_controller = entity_manager.create_entity();
    component_storage.add_component<Script>(
        highlight_controller, Script{"scripts/gem_highlight.lua", false});

    // Initialize game score
    blackboard.set<int>("game.score", 0);

    // Initialize level 1 game state
    game_state_system.init_level(1, blackboard);

    // Create ResourceManager (loads textures/fonts from assets directory).
    // Held by unique_ptr so it can be destroyed explicitly at shutdown
    // BEFORE TTF_Quit()/SDL_Quit() — its destructor calls SDL_DestroyTexture and
    // TTF_CloseFont, which must run while SDL/TTF are still initialized.
    auto resource_manager_ptr =
        std::make_unique<ResourceManager>(renderer.get(), project_paths::assets_dir());
    ResourceManager& resource_manager = *resource_manager_ptr;

    // Create Timer with target FPS (CLI override or default 60)
    Timer timer(opts.fps > 0 ? static_cast<double>(opts.fps) : 60.0);
    if (opts.seed.has_value()) {
        timer.set_deterministic(true);
    }
    timer.update_blackboard(blackboard);

    // Create engine systems
    InputSystem input_system;
    MovementSystem movement_system;
    RenderSystem render_system(renderer.get(), resource_manager);
    render_system.set_background_texture("");
    render_system.set_background_color(38, 22, 62);
    CameraSystem camera_system;
    CameraControlSystem camera_control_system;
    HUDSystem hud_system(renderer.get(), resource_manager, 800, 600);

    // Create engine simulation systems
    RotationSystem rotation_system;
    BruteForceStrategy brute_force_strategy;
    CollisionSystem collision_system(brute_force_strategy);
    WrapSystem wrap_system;
    LifetimeSystem lifetime_system;

    // Lua scripting
    LuaManager lua_manager;
    ScriptSystem script_system(lua_manager);

    // Debug state
    bool debug_paused = false;
    bool debug_hud_visible = false;
    bool step_requested = false;

    // Interactive dump/trace capture (J/T keys). One-shot: set when the key is
    // pressed or injected, folded into is_dump_frame/is_trace_frame, then cleared
    // after the step completes (alongside step_requested).
    bool force_dump_this_step = false;   // J: dump this frame (before -> advance -> after)
    bool force_trace_this_step = false;  // T: full per-system trace of this frame

    // Apply --paused CLI option
    if (opts.paused) {
        debug_paused = true;
        debug_hud_visible = true;
    }

    // Create log directory for this run
    std::string log_dir = create_log_directory(opts.clear_logs);
    std::cout << "Log directory: " << log_dir << std::endl;

    // Create screenshot system
    ScreenshotSystem screenshot_system(renderer.get(), log_dir);

    // Edge detection state
    bool f1_was_pressed = false;
    bool f2_was_pressed = false;
    bool f10_was_pressed = false;
    bool j_was_pressed = false;
    bool t_was_pressed = false;

    // Key injection state: track whether arrow keys were injected last frame
    bool injected_arrow_last_frame = false;

    // Create DebugHUDSystem (overlay alpha from GameData.json via Blackboard)
    uint8_t debug_overlay_alpha = static_cast<uint8_t>(
        blackboard.get_or<int>("debug.overlay_alpha", 128));
    DebugHUDSystem debug_hud_system(renderer.get(), resource_manager, 800, 600,
                                    debug_overlay_alpha);

    // === Debug infrastructure for frame dump/trace ===
    std::unique_ptr<PropertyAccessorAdapter> prop_accessor;
    std::unique_ptr<TypeIntrospectorAdapter> introspector;
    std::unique_ptr<EntityMapperAdapter> ent_mapper;
    std::unique_ptr<BlackboardAccessor> bb_accessor;
    std::unique_ptr<engine::debug::JSONSerializer> json_serializer;

    bool dump_trace_enabled = !opts.dump_frames.empty() || !opts.trace_frames.empty();

    // The serializer is needed for frame-number-driven --dump/--trace AND for the
    // interactive J/T keys. dump_trace_enabled keeps its meaning: it gates ONLY the
    // frame-number auto-dump matching below. The debug stack is built whenever either
    // is in play. (J/T serialize nothing until pressed.)
    bool serializer_needed = dump_trace_enabled || opts.debug_keys;

    if (serializer_needed) {
        prop_accessor = std::make_unique<PropertyAccessorAdapter>();
        introspector = std::make_unique<TypeIntrospectorAdapter>();
        ent_mapper = std::make_unique<EntityMapperAdapter>();

        // Register component types with adapter classes
        prop_accessor->register_component<Position>("Position");
        introspector->register_struct("Position",
            {{"x", "float"}, {"y", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& p = std::any_cast<const Position&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["x"] = make_float_value(static_cast<double>(p.x));
                obj["y"] = make_float_value(static_cast<double>(p.y));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Size>("Size");
        introspector->register_struct("Size",
            {{"height", "float"}, {"width", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& s = std::any_cast<const Size&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["width"] = make_float_value(static_cast<double>(s.width));
                obj["height"] = make_float_value(static_cast<double>(s.height));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Color>("Color");
        introspector->register_struct("Color",
            {{"a", "uint8_t"}, {"b", "uint8_t"}, {"g", "uint8_t"}, {"r", "uint8_t"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& c = std::any_cast<const Color&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["r"] = make_int_value(static_cast<int64_t>(c.r));
                obj["g"] = make_int_value(static_cast<int64_t>(c.g));
                obj["b"] = make_int_value(static_cast<int64_t>(c.b));
                obj["a"] = make_int_value(static_cast<int64_t>(c.a));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Velocity>("Velocity");
        introspector->register_struct("Velocity",
            {{"dx", "float"}, {"dy", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& vel = std::any_cast<const Velocity&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["dx"] = make_float_value(static_cast<double>(vel.dx));
                obj["dy"] = make_float_value(static_cast<double>(vel.dy));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Input>("Input");
        introspector->register_struct("Input",
            {{"down", "bool"}, {"fire", "bool"}, {"left", "bool"}, {"right", "bool"}, {"up", "bool"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& inp = std::any_cast<const Input&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["up"] = make_bool_value(inp.up);
                obj["down"] = make_bool_value(inp.down);
                obj["left"] = make_bool_value(inp.left);
                obj["right"] = make_bool_value(inp.right);
                obj["fire"] = make_bool_value(inp.fire);
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Images>("Images");
        introspector->register_struct("Images",
            {{"active_index", "uint32_t"}, {"filenames", "vector<std::string>"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& img = std::any_cast<const Images&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["active_index"] = make_int_value(static_cast<int64_t>(img.active_index));
                // filenames as array of strings
                std::vector<std::unique_ptr<engine::debug::Value>> arr;
                for (const auto& fn : img.filenames) {
                    arr.push_back(make_string_value(fn));
                }
                auto arr_val = std::make_unique<engine::debug::Value>();
                arr_val->type = engine::debug::Value::Type::Array;
                arr_val->data = std::move(arr);
                obj["filenames"] = std::move(arr_val);
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<ScreenPosition>("ScreenPosition");
        introspector->register_struct("ScreenPosition",
            {{"x", "float"}, {"y", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& sp = std::any_cast<const ScreenPosition&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["x"] = make_float_value(static_cast<double>(sp.x));
                obj["y"] = make_float_value(static_cast<double>(sp.y));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Rotation>("Rotation");
        introspector->register_struct("Rotation",
            {{"angle", "float"}, {"angular_velocity", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& r = std::any_cast<const Rotation&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["angle"] = make_float_value(static_cast<double>(r.angle));
                obj["angular_velocity"] = make_float_value(static_cast<double>(r.angular_velocity));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<WrapAround>("WrapAround");
        introspector->register_struct("WrapAround",
            {},
            [](const std::any& /*v*/) -> engine::debug::Value {
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                val.data = std::move(obj);
                return val;
            });

        // Game-specific components for Gem Crush debugging
        prop_accessor->register_component<GridPosition>("GridPosition");
        introspector->register_struct("GridPosition",
            {{"col", "int"}, {"row", "int"}, {"visual_row", "float"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& gp = std::any_cast<const GridPosition&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["col"] = make_int_value(static_cast<int64_t>(gp.col));
                obj["row"] = make_int_value(static_cast<int64_t>(gp.row));
                obj["visual_row"] = make_float_value(static_cast<double>(gp.visual_row));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<BlockType>("BlockType");
        introspector->register_struct("BlockType",
            {{"color_index", "int"}, {"gem_color", "string"}, {"is_selected", "bool"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& bt = std::any_cast<const BlockType&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["gem_color"] = make_string_value(bt.gem_color);
                obj["color_index"] = make_int_value(static_cast<int64_t>(bt.color_index));
                obj["is_selected"] = make_bool_value(bt.is_selected);
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Falling>("Falling");
        introspector->register_struct("Falling",
            {{"speed", "float"}, {"target_row", "int"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& f = std::any_cast<const Falling&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["target_row"] = make_int_value(static_cast<int64_t>(f.target_row));
                obj["speed"] = make_float_value(static_cast<double>(f.speed));
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Matched>("Matched");
        introspector->register_struct("Matched",
            {},
            [](const std::any& /*v*/) -> engine::debug::Value {
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<Animation>("Animation");
        introspector->register_struct("Animation",
            {{"current_frame", "int"}, {"start_frame", "int"}, {"frame_count", "int"},
             {"frame_duration", "float"},
             {"elapsed", "float"}, {"looping", "bool"}, {"playing", "bool"},
             {"finished", "bool"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& a = std::any_cast<const Animation&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["current_frame"] = make_int_value(static_cast<int64_t>(a.current_frame));
                obj["start_frame"] = make_int_value(static_cast<int64_t>(a.start_frame));
                obj["frame_count"] = make_int_value(static_cast<int64_t>(a.frame_count));
                obj["frame_duration"] = make_float_value(static_cast<double>(a.frame_duration));
                obj["elapsed"] = make_float_value(static_cast<double>(a.elapsed));
                obj["looping"] = make_bool_value(a.looping);
                obj["playing"] = make_bool_value(a.playing);
                obj["finished"] = make_bool_value(a.finished);
                val.data = std::move(obj);
                return val;
            });

        prop_accessor->register_component<SpriteSheet>("SpriteSheet");
        introspector->register_struct("SpriteSheet",
            {{"atlas_filename", "string"}, {"frame_width", "int"}, {"frame_height", "int"},
             {"columns", "int"}, {"total_frames", "int"}, {"current_frame", "int"}},
            [](const std::any& v) -> engine::debug::Value {
                const auto& ss = std::any_cast<const SpriteSheet&>(v);
                engine::debug::Value val;
                val.type = engine::debug::Value::Type::Object;
                std::unordered_map<std::string, std::unique_ptr<engine::debug::Value>> obj;
                obj["atlas_filename"] = make_string_value(ss.atlas_filename);
                obj["frame_width"] = make_int_value(static_cast<int64_t>(ss.frame_width));
                obj["frame_height"] = make_int_value(static_cast<int64_t>(ss.frame_height));
                obj["columns"] = make_int_value(static_cast<int64_t>(ss.columns));
                obj["total_frames"] = make_int_value(static_cast<int64_t>(ss.total_frames));
                obj["current_frame"] = make_int_value(static_cast<int64_t>(ss.current_frame));
                val.data = std::move(obj);
                return val;
            });

        // Create BlackboardAccessor and JSONSerializer
        bb_accessor = std::make_unique<BlackboardAccessor>(blackboard);
        json_serializer = std::make_unique<engine::debug::JSONSerializer>(
            *prop_accessor, *introspector, *ent_mapper, bb_accessor.get());

        // Populate entity mapper from blackboard entity.id.* keys (dynamic mapping)
        {
            int logical = 0;
            auto all_keys = blackboard.get_all_keys();
            std::sort(all_keys.begin(), all_keys.end());
            for (const auto& key : all_keys) {
                if (key.rfind("entity.id.", 0) == 0) {
                    try {
                        Entity actual = blackboard.get<Entity>(key);
                        ent_mapper->map(logical, actual);
                        ++logical;
                    } catch (...) {}
                }
            }
        }
    }

    std::cout << "Gem Crush initialized:" << std::endl;
    std::cout << "  Active entities: " << entity_manager.active_count() << std::endl;
    std::cout << "  Target FPS: " << (opts.fps > 0 ? opts.fps : 60) << std::endl;
    std::cout << "  Window: 800x600" << std::endl;
    std::cout << "  Coordinate system: World space (0,0 = bottom-left), Y up" << std::endl;
    std::cout << std::endl;
    std::cout << "Controls:" << std::endl;
    std::cout << "  H                 - Toggle HUD visibility" << std::endl;
    std::cout << "  F1                - Toggle debug pause" << std::endl;
    std::cout << "  F2                - Single step (while paused)" << std::endl;
    std::cout << "  J                 - Dump this frame (before/after)" << std::endl;
    std::cout << "  T                 - Trace this frame (per-system)" << std::endl;
    std::cout << "  F10               - Toggle debug HUD" << std::endl;
    std::cout << "  ESC / Close       - Exit" << std::endl;

    // --- Debug capture helpers (shared by J dump and T trace) ---
    // render_scene draws the full frame to the back buffer (camera + gem board
    // + world border + HUD). Used by the normal end-of-frame render AND the
    // before/after screen captures, so a capture is always pixel-identical to
    // what the frame would display — they never diverge.
    auto render_scene = [&]() {
        camera_system.update(component_storage, blackboard);
        render_system.clear_background();
        render_system.render(component_storage, blackboard);
        render_system.draw_world_border(blackboard);
        hud_system.render(component_storage, blackboard);
        debug_hud_system.render(debug_hud_visible, debug_paused, timer.get_frame_count(),
                                blackboard, entity_manager.active_count());
    };
    // capture_bmp reads the current back buffer and writes a BMP to `path`.
    // The caller must render_scene() first so the buffer holds the intended frame.
    auto capture_bmp = [&](const std::string& path) {
        SDL_Surface* surface = SDL_RenderReadPixels(renderer.get(), nullptr);
        if (!surface) {
            std::cerr << "[Screenshot] SDL_RenderReadPixels failed: "
                      << SDL_GetError() << std::endl;
            return;
        }
        if (!SDL_SaveBMP(surface, path.c_str())) {
            std::cerr << "[Screenshot] SDL_SaveBMP failed: " << SDL_GetError() << std::endl;
        } else {
            std::cout << "  [Screenshot] " << path << std::endl;
        }
        SDL_DestroySurface(surface);
    };

    struct DayConfig {
        std::string first_fairy_name;
        std::string first_fairy_image;
        std::string second_fairy_name;
        std::string second_fairy_image;
        std::string third_fairy_name;
        std::string third_fairy_image;
        bool has_third_fairy;
        std::string fourth_fairy_name;
        std::string fourth_fairy_image;
        bool has_fourth_fairy;
        std::array<int, 4> ingredient_stock;
    };

    const std::array<DayConfig, 3> days {{
        {"Moon Fairy", "MoonFairy.png", "Flower Fairy", "FlowerFairy.png",
            "", "", false, "", "", false, {2, 1, 1, 1}},
        {"Water Fairy", "WaterFairy.png", "Lantern Fairy", "LanternFairy.png",
            "Star Fairy", "StarFairy.png", true, "", "", false, {2, 1, 2, 1}},
        {"Sky Fairy", "SkyFairy.png", "Purple Fairy", "PurpleFairy.png",
            "Grass Fairy", "GrassFairy.png", true,
            "Apricot Fairy", "ApricotFairy.png", true, {2, 2, 2, 2}}
    }};

    auto set_text = [&](Entity entity, const std::string& content) {
        auto text = component_storage.get_component<Text>(entity);
        if (text.has_value()) {
            text->get().content = content;
        }
    };

    auto set_text_font_size = [&](Entity entity, float font_size) {
        auto text = component_storage.get_component<Text>(entity);
        if (text.has_value()) {
            text->get().font_size = font_size;
        }
    };

    auto restore_playing_text = [&]() {
        for (const auto& [entity, content] : playing_texts) {
            set_text(entity, content);
        }
    };

    // Apply the sprite and label positions configured for each fairy in GameData.json.
    auto set_fairy_layout = [&](Entity fairy, Entity label, const nlohmann::json& layout) {
        const UiRect sprite = ui_rect(layout.at("sprite"));
        const auto& label_data = layout.at("label");
        auto position = component_storage.get_component<Position>(fairy);
        auto fairy_size = component_storage.get_component<Size>(fairy);
        auto label_position = component_storage.get_component<ScreenPosition>(label);
        if (position.has_value()) position->get() = Position{sprite.x, sprite.y};
        if (fairy_size.has_value()) fairy_size->get() = Size{sprite.width, sprite.height};
        if (label_position.has_value()) {
            label_position->get() = ScreenPosition{
                label_data.at("x").get<float>(), label_data.at("y").get<float>()
            };
        }
    };

    // Keep a fairy's needs label and potion card directly beneath that fairy.
    auto set_request_layout = [&](Entity card, Entity needs_label, Entity potion_label,
                                  Entity recipe_label, Entity recipe_second_label,
                                  Entity recipe_third_label,
                                  const nlohmann::json& layout) {
        const auto& request = layout.at("request");
        const UiRect card_rect = ui_rect(request.at("card"));
        const auto set_label_position = [&](Entity entity, const nlohmann::json& position) {
            auto screen_position = component_storage.get_component<ScreenPosition>(entity);
            if (screen_position.has_value()) {
                screen_position->get() = ScreenPosition{
                    position.at("x").get<float>(), position.at("y").get<float>()
                };
            }
        };

        auto card_position = component_storage.get_component<Position>(card);
        auto card_size = component_storage.get_component<Size>(card);
        if (card_position.has_value()) card_position->get() = Position{card_rect.x, card_rect.y};
        if (card_size.has_value()) card_size->get() = Size{card_rect.width, card_rect.height};
        set_label_position(needs_label, request.at("needs"));
        set_label_position(potion_label, request.at("potion"));
        set_label_position(recipe_label, request.at("recipe"));
        if (request.contains("recipe_second")) {
            set_label_position(recipe_second_label, request.at("recipe_second"));
        }
        if (request.contains("recipe_third")) {
            set_label_position(recipe_third_label, request.at("recipe_third"));
        }
    };

    auto load_day = [&](int day_index) {
        auto day_state = component_storage.get_component<PotionDayState>(potion_controller);
        auto cauldron = component_storage.get_component<PotionCauldron>(potion_controller);
        if (!day_state.has_value() || !cauldron.has_value()) {
            throw std::runtime_error("Potion Witch ECS controller is missing state components");
        }
        day_state->get().current_day = day_index;
        const DayConfig& day = days[day_index];
        const auto& fairy_layouts = potion_witch_ui.at("fairy_layouts").at(day_index);
        const auto& variation = potion_witch_card_variations
            .at(day_state->get().card_variation).at("days").at(day_index);
        const auto& cards = variation.at("cards");
        const float potion_title_font_size = day.has_fourth_fairy ? 13.0f : 20.0f;
        const float recipe_font_size = day.has_fourth_fairy ? 10.0f :
            (day.has_third_fairy ? 11.0f : 15.0f);

        const std::array<Entity, 4> request_cards {{
            truth_recipe_card, love_recipe_card, third_recipe_card, fourth_recipe_card
        }};
        const std::size_t active_request_count = day.has_fourth_fairy ? 4 :
            (day.has_third_fairy ? 3 : 2);
        day_state->get().active_request_count = static_cast<int>(active_request_count);

        for (Entity card : request_cards) {
            auto request = component_storage.get_component<PotionRequest>(card);
            if (!request.has_value()) continue;
            request->get().potion_name.clear();
            request->get().recipe_options.clear();
            request->get().active = false;
            request->get().completed = false;
        }

        const auto ingredient_entity = [&](const std::string& ingredient_name) {
            for (Entity entity : component_storage.entities_with_component<PotionIngredient>()) {
                auto ingredient = component_storage.get_component<PotionIngredient>(entity);
                if (ingredient.has_value() && ingredient->get().name == ingredient_name) {
                    return entity;
                }
            }
            throw std::runtime_error("Recipe references an unknown ingredient: " + ingredient_name);
        };
        std::array<const nlohmann::json*, 4> cards_by_slot {};
        // Cards may be listed in any order in JSON. fairy_index maps each
        // definition back to its ECS request-card entity before rendering or input.
        for (std::size_t i = 0; i < cards.size(); ++i) {
            const auto& card_data = cards.at(i);
            const std::size_t fairy_index = card_data.at("fairy_index").get<std::size_t>();
            if (fairy_index >= request_cards.size()) {
                throw std::runtime_error("Card variation has an invalid fairy_index");
            }
            if (cards_by_slot[fairy_index]) {
                throw std::runtime_error("Card variation has a duplicate fairy_index");
            }
            cards_by_slot.at(fairy_index) = &card_data;

            auto request = component_storage.get_component<PotionRequest>(request_cards[fairy_index]);
            if (!request.has_value()) {
                throw std::runtime_error("Potion request entity is missing its component");
            }
            request->get().active = fairy_index < active_request_count;
            request->get().potion_name = card_data.at("potion").get<std::string>();
            for (const auto& option : card_data.at("options")) {
                request->get().recipe_options.push_back({
                    ingredient_entity(option.at(0).get<std::string>()),
                    ingredient_entity(option.at(1).get<std::string>())
                });
            }
        }
        for (std::size_t i = 0; i < active_request_count; ++i) {
            if (!cards_by_slot[i]) {
                throw std::runtime_error("Card variation is missing an active fairy card");
            }
        }
        const auto request_for = [&](std::size_t slot) -> PotionRequest& {
            return component_storage.get_component<PotionRequest>(request_cards.at(slot))->get();
        };

        for (Entity potion_label : {truth_potion_label, love_potion_label,
                                    third_potion_label, fourth_potion_label}) {
            set_text_font_size(potion_label, potion_title_font_size);
        }
        for (Entity recipe_label : {truth_recipe_label, truth_recipe_second_label,
                                    truth_recipe_third_label,
                                    love_recipe_first_label, love_recipe_second_label,
                                    love_recipe_third_label, third_recipe_label,
                                    third_recipe_second_label, third_recipe_third_label,
                                    fourth_recipe_label, fourth_recipe_second_label,
                                    fourth_recipe_third_label}) {
            set_text_font_size(recipe_label, recipe_font_size);
        }

        component_storage.add_component<Images>(first_fairy, Images{
            std::vector<std::string>{day.first_fairy_image}, 0
        });
        component_storage.add_component<Images>(second_fairy, Images{
            std::vector<std::string>{day.second_fairy_image}, 0
        });
        set_text(moon_fairy_label, day.first_fairy_name);
        set_text(flower_fairy_label, day.second_fairy_name);
        set_fairy_layout(first_fairy, moon_fairy_label, fairy_layouts.at("first"));
        set_fairy_layout(second_fairy, flower_fairy_label, fairy_layouts.at("second"));
        set_request_layout(truth_recipe_card, truth_request_label, truth_potion_label,
                   truth_recipe_label, truth_recipe_second_label, truth_recipe_third_label,
                           fairy_layouts.at("first"));
        set_request_layout(love_recipe_card, love_request_label, love_potion_label,
               love_recipe_first_label, love_recipe_second_label, love_recipe_third_label,
                   fairy_layouts.at("second"));
        set_text(truth_request_label, "needs");
        set_text(truth_potion_label, request_for(0).potion_name);
        set_text(truth_recipe_label, cards_by_slot[0]->at("recipe").get<std::string>());
        set_text(truth_recipe_second_label, cards_by_slot[0]->at("recipe_second").get<std::string>());
        set_text(truth_recipe_third_label, cards_by_slot[0]->value("recipe_third", ""));
        set_text(love_request_label, "needs");
        set_text(love_potion_label, request_for(1).potion_name);
        set_text(love_recipe_first_label, cards_by_slot[1]->at("recipe").get<std::string>());
        set_text(love_recipe_second_label, cards_by_slot[1]->at("recipe_second").get<std::string>());
        set_text(love_recipe_third_label, cards_by_slot[1]->value("recipe_third", ""));

        if (day.has_third_fairy) {
            component_storage.add_component<Images>(third_fairy, Images{
                std::vector<std::string>{day.third_fairy_image}, 0
            });
            set_fairy_layout(third_fairy, third_fairy_label, fairy_layouts.at("third"));
            set_request_layout(third_recipe_card, third_request_label, third_potion_label,
                               third_recipe_label, third_recipe_second_label,
                               third_recipe_third_label,
                               fairy_layouts.at("third"));
            set_text(third_fairy_label, day.third_fairy_name);
            component_storage.add_component<Color>(third_recipe_card, Color{62, 40, 88, 255});
            set_text(third_request_label, "needs");
            set_text(third_potion_label, request_for(2).potion_name);
            set_text(third_recipe_label, cards_by_slot[2]->at("recipe").get<std::string>());
            set_text(third_recipe_second_label, cards_by_slot[2]->at("recipe_second").get<std::string>());
            set_text(third_recipe_third_label, cards_by_slot[2]->value("recipe_third", ""));
        } else {
            // Remove Day 2-only art and labels before showing a two-fairy day.
            component_storage.remove_component<Images>(third_fairy);
            component_storage.remove_component<Color>(third_recipe_card);
            set_text(third_fairy_label, "");
            set_text(third_request_label, "");
            set_text(third_request_arrow, "");
            set_text(third_potion_label, "");
            set_text(third_recipe_label, "");
            set_text(third_recipe_second_label, "");
            set_text(third_recipe_third_label, "");
        }

        if (day.has_fourth_fairy) {
            component_storage.add_component<Images>(fourth_fairy, Images{
                std::vector<std::string>{day.fourth_fairy_image}, 0
            });
            set_fairy_layout(fourth_fairy, fourth_fairy_label, fairy_layouts.at("fourth"));
            set_request_layout(fourth_recipe_card, fourth_request_label, fourth_potion_label,
                               fourth_recipe_label, fourth_recipe_second_label,
                               fourth_recipe_third_label,
                               fairy_layouts.at("fourth"));
            set_text(fourth_fairy_label, day.fourth_fairy_name);
            component_storage.add_component<Color>(fourth_recipe_card, Color{62, 40, 88, 255});
            set_text(fourth_request_label, "needs");
            set_text(fourth_potion_label, request_for(3).potion_name);
            set_text(fourth_recipe_label, cards_by_slot[3]->at("recipe").get<std::string>());
            set_text(fourth_recipe_second_label, cards_by_slot[3]->at("recipe_second").get<std::string>());
            set_text(fourth_recipe_third_label, cards_by_slot[3]->value("recipe_third", ""));
        } else {
            // Remove Day 3-only art and labels before showing an earlier day.
            component_storage.remove_component<Images>(fourth_fairy);
            component_storage.remove_component<Color>(fourth_recipe_card);
            set_text(fourth_fairy_label, "");
            set_text(fourth_request_label, "");
            set_text(fourth_request_arrow, "");
            set_text(fourth_potion_label, "");
            set_text(fourth_recipe_label, "");
            set_text(fourth_recipe_second_label, "");
            set_text(fourth_recipe_third_label, "");
        }

        for (std::size_t i = 0; i < potion_witch_ui.at("ingredients").size(); ++i) {
            const std::string ingredient_name = potion_witch_ui.at("ingredients").at(i)
                .at("name").get<std::string>();
            Entity ingredient = ingredient_entity(ingredient_name);
            component_storage.get_component<PotionIngredient>(ingredient)->get().stock =
                variation.at("ingredient_stock").at(i).get<int>();
        }

        const std::string day_label_key = "entity.id.day_label";
        if (blackboard.has(day_label_key)) {
            set_text(blackboard.get<Entity>(day_label_key),
                     "Day " + std::to_string(day_index + 1) + " - Help " +
                     (day.has_fourth_fairy ? "all four fairies" :
                      (day.has_third_fairy ? "all three fairies" : "both fairies")));
        }

        cauldron->get().selected_ingredients.clear();
        cauldron->get().highlighted_request = POTION_NO_ENTITY;
        cauldron->get().status = "Pick up to two ingredients.";
        cauldron->get().brew_requested = false;
        potion_ui_system.update(component_storage, blackboard);
    };

    // These labels are not part of the normal two-fairy text list, so clear them explicitly.
    auto hide_optional_day_text = [&]() {
        set_text(third_fairy_label, "");
        set_text(third_request_label, "");
        set_text(third_request_arrow, "");
        set_text(third_potion_label, "");
        set_text(third_recipe_label, "");
        set_text(third_recipe_second_label, "");
        set_text(third_recipe_third_label, "");
        set_text(fourth_fairy_label, "");
        set_text(fourth_request_label, "");
        set_text(fourth_request_arrow, "");
        set_text(fourth_potion_label, "");
        set_text(fourth_recipe_label, "");
        set_text(fourth_recipe_second_label, "");
        set_text(fourth_recipe_third_label, "");
    };

    auto show_day_complete = [&]() {
        const int completed_day = component_storage
            .get_component<PotionDayState>(potion_controller)->get().current_day;
        blackboard.set<std::string>("potion_witch.state", "day_complete");
        component_storage.add_component<Color>(day_complete_overlay, Color{38, 22, 62, 255});
        component_storage.add_component<Color>(day_complete_panel, Color{62, 40, 88, 255});

        set_text(day_complete_title,
                 "Day " + std::to_string(completed_day + 1) + " Finished!");
        set_text(day_complete_message, "All fairies received their potions.");
        set_text(day_complete_hint, "New fairies and ingredients await.");
        component_storage.add_component<Color>(next_day_button, Color{190, 150, 100, 255});
        set_text(next_day_label, "Next Day");
        component_storage.add_component<Images>(day_complete_witch, Images{
            std::vector<std::string>{"witch.png"}, 0
        });

        for (const auto& [entity, content] : playing_texts) {
            auto text = component_storage.get_component<Text>(entity);
            if (text.has_value()) {
                text->get().content.clear();
            }
        }
        hide_optional_day_text();
    };

    auto show_win = [&]() {
        blackboard.set<std::string>("potion_witch.state", "win");
        component_storage.add_component<Color>(win_overlay, Color{38, 22, 62, 255});
        component_storage.add_component<Color>(win_panel, Color{62, 40, 88, 255});

        set_text(win_title, "You Win!");
        set_text(win_message, "Every fairy received a potion.");
        set_text(win_hint, "All three days are complete.");
        component_storage.add_component<Color>(play_again_button, Color{190, 150, 100, 255});
        set_text(play_again_label, "Play Again");

        for (const auto& [entity, content] : playing_texts) {
            auto text = component_storage.get_component<Text>(entity);
            if (text.has_value()) {
                text->get().content.clear();
            }
        }
        hide_optional_day_text();
    };

    auto show_lose = [&]() {
        blackboard.set<std::string>("potion_witch.state", "lose");
        component_storage.add_component<Color>(lose_overlay, Color{38, 22, 62, 255});
        component_storage.add_component<Color>(lose_panel, Color{82, 42, 68, 255});

        component_storage.get_component<Text>(lose_title)->get().content = "No Potion Left";
        component_storage.get_component<Text>(lose_message)->get().content =
            "The remaining ingredients cannot help every fairy.";
        component_storage.get_component<Text>(lose_hint)->get().content =
            "Try a different recipe next time.";

        for (const auto& [entity, content] : playing_texts) {
            auto text = component_storage.get_component<Text>(entity);
            if (text.has_value()) {
                text->get().content.clear();
            }
        }
        hide_optional_day_text();
    };

    load_day(0);

    // load_day populates gameplay labels, but the initial title screen must be
    // the only visible UI until the player selects Start Game.
    for (const auto& [entity, content] : playing_texts) {
        set_text(entity, "");
    }
    hide_optional_day_text();

    // === Main Loop ===

    bool running = true;

    while (running) {
        // 1. Start frame timing
        timer.start_frame();

        // 2. Process input events and update Input components
        input_system.process_events(component_storage, running, blackboard);

        // 3. H key toggle for HUD visibility (edge detection via keyboard state)
        {
            const bool* keys = SDL_GetKeyboardState(nullptr);
            static bool h_was_pressed = false;
            bool h_is_pressed = keys[SDL_SCANCODE_H];
            if (h_is_pressed && !h_was_pressed) {
                bool hud_visible = blackboard.get_or<bool>("hud_visible", true);
                blackboard.set("hud_visible", !hud_visible);
            }
            h_was_pressed = h_is_pressed;
        }

        // Debug key processing (edge detection via keyboard state)
        {
            const bool* keys = SDL_GetKeyboardState(nullptr);
            bool f1_is_pressed = keys[SDL_SCANCODE_F1];
            bool f2_is_pressed = keys[SDL_SCANCODE_F2];
            bool f10_is_pressed = keys[SDL_SCANCODE_F10];

            // F1: toggle pause
            if (should_toggle(f1_was_pressed, f1_is_pressed)) {
                apply_pause_toggle(debug_paused, debug_hud_visible);
            }

            // F10: toggle debug HUD visibility
            if (should_toggle(f10_was_pressed, f10_is_pressed)) {
                debug_hud_visible = !debug_hud_visible;
            }

            // F2: single step (only when paused)
            if (should_step(debug_paused, f2_was_pressed, f2_is_pressed)) {
                step_requested = true;
            }

            // J: dump this frame, T: trace this frame (interactive, one-shot).
            // Arms the capture and, when paused, forces exactly one frame to advance.
            // Guarded by json_serializer so J/T are no-ops under --no-debug-keys.
            bool j_is_pressed = keys[SDL_SCANCODE_J];
            bool t_is_pressed = keys[SDL_SCANCODE_T];
            if (should_toggle(j_was_pressed, j_is_pressed) && json_serializer) {
                force_dump_this_step = true;
                if (debug_paused) step_requested = true;
            }
            if (should_toggle(t_was_pressed, t_is_pressed) && json_serializer) {
                force_trace_this_step = true;
                if (debug_paused) step_requested = true;
            }

            f1_was_pressed = f1_is_pressed;
            f2_was_pressed = f2_is_pressed;
            f10_was_pressed = f10_is_pressed;
            j_was_pressed = j_is_pressed;
            t_was_pressed = t_is_pressed;
        }

        // --- Key action injection from --keys CLI option ---
        // Clear arrow key flags injected on the previous frame (single-frame press)
        if (injected_arrow_last_frame) {
            auto entities = component_storage.entities_with_component<Input>();
            for (Entity e : entities) {
                auto input_opt = component_storage.get_component<Input>(e);
                if (input_opt.has_value()) {
                    Input& input = input_opt->get();
                    input.left = false;
                    input.right = false;
                    input.up = false;
                    input.down = false;
                    input.fire = false;
                }
            }
            injected_arrow_last_frame = false;
        }

        // Inject synthetic key presses for the current frame
        {
            uint64_t current_frame = timer.get_frame_count();
            bool arrow_injected = false;
            for (const auto& ka : opts.keys) {
                if (ka.frame != current_frame) continue;

                // Arrow keys: set Input component flags
                if (ka.key == "LEFT" || ka.key == "RIGHT" ||
                    ka.key == "UP" || ka.key == "DOWN") {
                    auto entities = component_storage.entities_with_component<Input>();
                    for (Entity e : entities) {
                        auto input_opt = component_storage.get_component<Input>(e);
                        if (input_opt.has_value()) {
                            Input& input = input_opt->get();
                            if (ka.key == "LEFT")  input.left = true;
                            if (ka.key == "RIGHT") input.right = true;
                            if (ka.key == "UP")    input.up = true;
                            if (ka.key == "DOWN")  input.down = true;
                        }
                    }
                    arrow_injected = true;
                }
                // Debug/control keys: simulate their effect directly
                else if (ka.key == "F1") {
                    apply_pause_toggle(debug_paused, debug_hud_visible);
                }
                else if (ka.key == "F2") {
                    if (debug_paused) {
                        step_requested = true;
                    }
                }
                else if (ka.key == "F10") {
                    debug_hud_visible = !debug_hud_visible;
                }
                else if (ka.key == "H") {
                    bool hud_visible = blackboard.get_or<bool>("hud_visible", true);
                    blackboard.set("hud_visible", !hud_visible);
                }
                else if (ka.key == "J") {
                    // Dump this frame (one-shot); advance one frame when paused.
                    if (json_serializer) {
                        force_dump_this_step = true;
                        if (debug_paused) step_requested = true;
                    }
                }
                else if (ka.key == "T") {
                    // Trace this frame (one-shot); advance one frame when paused.
                    if (json_serializer) {
                        force_trace_this_step = true;
                        if (debug_paused) step_requested = true;
                    }
                }
                else if (ka.key == "ESC") {
                    running = false;
                }
                else if (ka.key == "SPACE") {
                    auto entities = component_storage.entities_with_component<Input>();
                    for (Entity e : entities) {
                        auto input_opt = component_storage.get_component<Input>(e);
                        if (input_opt.has_value()) {
                            input_opt->get().fire = true;
                        }
                    }
                    arrow_injected = true;  // reuse the same clear mechanism
                }
            }
            injected_arrow_last_frame = arrow_injected;
        }

        // --- Log real mouse clicks as --clicks tokens for test capture ---
        if (blackboard.get_or<bool>("mouse.clicked", false)) {
            // Get raw screen coordinates (SDL top-left origin)
            float sx, sy;
            SDL_GetMouseState(&sx, &sy);
            std::cout << "[Click] Frame " << timer.get_frame_count()
                      << " → --clicks " << timer.get_frame_count()
                      << ":" << static_cast<int>(sx) << "," << static_cast<int>(sy)
                      << std::endl;
        }

        // --- Mouse click injection from --clicks CLI option ---
        {
            uint64_t current_frame = timer.get_frame_count();
            for (const auto& ca : opts.clicks) {
                if (ca.frame != current_frame) continue;

                // Read camera parameters from Blackboard (same as InputSystem)
                int win_w = blackboard.get_or<int>("window_width", 800);
                int win_h = blackboard.get_or<int>("window_height", 600);
                float zoom = blackboard.get_or<float>("camera.zoom", 1.0f);
                float lookat_x = blackboard.get_or<float>("camera.lookat.x", 0.0f);
                float lookat_y = blackboard.get_or<float>("camera.lookat.y", 0.0f);

                // Screen-to-world transform (same formula as InputSystem)
                double world_x = (static_cast<double>(ca.x) - win_w / 2.0) / zoom + lookat_x;
                double world_y = (static_cast<double>(win_h - ca.y) - win_h / 2.0) / zoom + lookat_y;

                blackboard.set("mouse.clicked", true);
                blackboard.set("mouse.x", world_x);
                blackboard.set("mouse.y", world_y);
            }
        }

        // --- Mouse-hover injection from --hover CLI option ---
        // Override the polled cursor world position so cursor-overlap behaviors
        // can be driven headlessly (no physical mouse). Mirrors --clicks injection.
        {
            uint64_t current_frame = timer.get_frame_count();
            for (const auto& hv : opts.hovers) {
                if (hv.frame == current_frame) {
                    blackboard.set("mouse.x", static_cast<double>(hv.x));
                    blackboard.set("mouse.y", static_cast<double>(hv.y));
                }
            }
        }

        if (blackboard.get_or<std::string>("potion_witch.state", "title") == "title" &&
            blackboard.get_or<bool>("mouse.clicked", false)) {
            const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
            const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);
            const bool clicked_start = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                                       mouse_y >= 205.0 && mouse_y <= 257.0;
            const bool clicked_instructions = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                mouse_y >= 162.0 && mouse_y <= 196.0;
            const bool clicked_credits = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                mouse_y >= 120.0 && mouse_y <= 154.0;

            if (clicked_start) {
                blackboard.set<std::string>("potion_witch.state", "playing");
                component_storage.remove_component<Color>(title_overlay);
                component_storage.remove_component<Color>(title_panel);
                component_storage.remove_component<Color>(start_button);
                component_storage.remove_component<Color>(instructions_button);
                component_storage.remove_component<Color>(credits_button);
                component_storage.remove_component<Images>(title_witch);

                for (Entity title_text : {title_name, title_subtitle, title_help, start_label,
                                          instructions_label, credits_label}) {
                    auto text = component_storage.get_component<Text>(title_text);
                    if (text.has_value()) {
                        text->get().content.clear();
                    }
                }

                for (const auto& [entity, content] : playing_texts) {
                    auto text = component_storage.get_component<Text>(entity);
                    if (text.has_value()) {
                        text->get().content = content;
                    }
                }
                // The start button overlaps the expanded request-card area.
                // Consume its click so no card is selected until the player
                // explicitly clicks that card.
                blackboard.set("mouse.clicked", false);
            } else if (clicked_instructions) {
                blackboard.set<std::string>("potion_witch.state", "instructions");
                component_storage.remove_component<Color>(start_button);
                component_storage.remove_component<Color>(instructions_button);
                component_storage.remove_component<Color>(credits_button);
                component_storage.remove_component<Images>(title_witch);

                for (Entity title_text : {title_name, title_subtitle, title_help, start_label,
                                          instructions_label, credits_label}) {
                    component_storage.get_component<Text>(title_text)->get().content.clear();
                }

                component_storage.get_component<Text>(instructions_title)->get().content =
                    "How to Play";
                component_storage.get_component<Text>(instructions_step_one)->get().content =
                    "1. Read each fairy's potion card.";
                component_storage.get_component<Text>(instructions_step_two)->get().content =
                    "2. Select up to two ingredients.";
                component_storage.get_component<Text>(instructions_step_three)->get().content =
                    "3. Press Brew to make a potion.";
                component_storage.get_component<Text>(instructions_step_four)->get().content =
                    "4. Save enough ingredients for everyone.";
                component_storage.get_component<Text>(instructions_warning)->get().content =
                    "A bad choice can make a request impossible.";
                component_storage.add_component<Color>(instructions_back_button,
                                                        Color{190, 150, 100, 255});
                component_storage.get_component<Text>(instructions_back_label)->get().content = "Back";
                blackboard.set("mouse.clicked", false);
            } else if (clicked_credits) {
                blackboard.set<std::string>("potion_witch.state", "credits");
                component_storage.remove_component<Color>(start_button);
                component_storage.remove_component<Color>(instructions_button);
                component_storage.remove_component<Color>(credits_button);
                component_storage.remove_component<Images>(title_witch);

                for (Entity title_text : {title_name, title_subtitle, title_help, start_label,
                                          instructions_label, credits_label}) {
                    component_storage.get_component<Text>(title_text)->get().content.clear();
                }

                component_storage.get_component<Text>(credits_title)->get().content = "Credits";
                component_storage.get_component<Text>(credits_gameplay)->get().content =
                    "Gameplay by Aliya Salmanova";
                component_storage.get_component<Text>(credits_art)->get().content =
                    "Art Assets made with AI";
                component_storage.get_component<Text>(credits_starter)->get().content =
                    "Starter code from Northeastern's";
                component_storage.get_component<Text>(credits_course)->get().content =
                    "Building Game Engines Course";
                component_storage.add_component<Color>(credits_back_button,
                                                        Color{190, 150, 100, 255});
                component_storage.get_component<Text>(credits_back_label)->get().content = "Back";
                blackboard.set("mouse.clicked", false);
            }
        }

        if (blackboard.get_or<std::string>("potion_witch.state", "title") == "instructions" &&
            blackboard.get_or<bool>("mouse.clicked", false)) {
            const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
            const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);
            const bool clicked_back = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                                      mouse_y >= 172.0 && mouse_y <= 210.0;

            if (clicked_back) {
                blackboard.set<std::string>("potion_witch.state", "title");
                component_storage.remove_component<Color>(instructions_back_button);
                for (Entity instructions_text : {instructions_title, instructions_step_one,
                                                 instructions_step_two, instructions_step_three,
                                                 instructions_step_four, instructions_warning,
                                                 instructions_back_label}) {
                    component_storage.get_component<Text>(instructions_text)->get().content.clear();
                }

                component_storage.add_component<Color>(start_button, Color{190, 150, 100, 255});
                component_storage.add_component<Color>(instructions_button, Color{140, 104, 160, 255});
                component_storage.add_component<Color>(credits_button, Color{99, 72, 128, 255});
                component_storage.add_component<Images>(title_witch, Images{
                    std::vector<std::string>{"witch.png"}, 0
                });
                component_storage.get_component<Text>(title_name)->get().content = "Potion Witch";
                component_storage.get_component<Text>(title_subtitle)->get().content =
                    "Brew potions for waiting fairies";
                component_storage.get_component<Text>(title_help)->get().content =
                    "Choose ingredients carefully to help everyone.";
                component_storage.get_component<Text>(start_label)->get().content = "Start Game";
                component_storage.get_component<Text>(instructions_label)->get().content = "Instructions";
                component_storage.get_component<Text>(credits_label)->get().content = "Credits";
                blackboard.set("mouse.clicked", false);
            }
        }

        if (blackboard.get_or<std::string>("potion_witch.state", "title") == "credits" &&
            blackboard.get_or<bool>("mouse.clicked", false)) {
            const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
            const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);
            const bool clicked_back = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                                      mouse_y >= 145.0 && mouse_y <= 183.0;

            if (clicked_back) {
                blackboard.set<std::string>("potion_witch.state", "title");
                component_storage.remove_component<Color>(credits_back_button);
                for (Entity credits_text : {credits_title, credits_gameplay, credits_art,
                                            credits_starter, credits_course, credits_back_label}) {
                    component_storage.get_component<Text>(credits_text)->get().content.clear();
                }

                component_storage.add_component<Color>(start_button, Color{190, 150, 100, 255});
                component_storage.add_component<Color>(instructions_button, Color{140, 104, 160, 255});
                component_storage.add_component<Color>(credits_button, Color{99, 72, 128, 255});
                component_storage.add_component<Images>(title_witch, Images{
                    std::vector<std::string>{"witch.png"}, 0
                });
                component_storage.get_component<Text>(title_name)->get().content = "Potion Witch";
                component_storage.get_component<Text>(title_subtitle)->get().content =
                    "Brew potions for waiting fairies";
                component_storage.get_component<Text>(title_help)->get().content =
                    "Choose ingredients carefully to help everyone.";
                component_storage.get_component<Text>(start_label)->get().content = "Start Game";
                component_storage.get_component<Text>(instructions_label)->get().content = "Instructions";
                component_storage.get_component<Text>(credits_label)->get().content = "Credits";
                blackboard.set("mouse.clicked", false);
            }
        }

        if (blackboard.get_or<std::string>("potion_witch.state", "title") == "day_complete" &&
            blackboard.get_or<bool>("mouse.clicked", false)) {
            const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
            const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);
            const bool clicked_next_day = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                                          mouse_y >= 195.0 && mouse_y <= 245.0;
            const int current_day = component_storage
                .get_component<PotionDayState>(potion_controller)->get().current_day;

            if (clicked_next_day && current_day < 2) {
                blackboard.set<std::string>("potion_witch.state", "playing");
                component_storage.remove_component<Color>(day_complete_overlay);
                component_storage.remove_component<Color>(day_complete_panel);
                component_storage.remove_component<Color>(next_day_button);
                component_storage.remove_component<Images>(day_complete_witch);
                set_text(day_complete_title, "");
                set_text(day_complete_message, "");
                set_text(day_complete_hint, "");
                set_text(next_day_label, "");
                restore_playing_text();
                load_day(current_day + 1);
                // Do not let the click that advanced the day also select a
                // newly created request card in the playing-state handler.
                blackboard.set("mouse.clicked", false);
            }
        }

        if (blackboard.get_or<std::string>("potion_witch.state", "title") == "win" &&
            blackboard.get_or<bool>("mouse.clicked", false)) {
            const double mouse_x = blackboard.get_or<double>("mouse.x", 0.0);
            const double mouse_y = blackboard.get_or<double>("mouse.y", 0.0);
            const bool clicked_play_again = mouse_x >= 310.0 && mouse_x <= 490.0 &&
                                            mouse_y >= 185.0 && mouse_y <= 235.0;

            if (clicked_play_again) {
                blackboard.set<std::string>("potion_witch.state", "playing");
                component_storage.remove_component<Color>(win_overlay);
                component_storage.remove_component<Color>(win_panel);
                component_storage.remove_component<Color>(play_again_button);
                set_text(win_title, "");
                set_text(win_message, "");
                set_text(win_hint, "");
                set_text(play_again_label, "");
                restore_playing_text();
                auto day_state = component_storage.get_component<PotionDayState>(potion_controller);
                day_state->get().card_variation = (day_state->get().card_variation + 1) %
                    static_cast<int>(potion_witch_card_variations.size());
                load_day(0);
                // A replay starts with no selected card; consume the button
                // click before the playing-state handler can inspect it.
                blackboard.set("mouse.clicked", false);
            }
        }

        // Potion Witch game rules run as focused ECS systems. The main loop only
        // delegates input, resolves the domain outcome, and presents overlays.
        potion_input_system.update(component_storage, blackboard);
        const PotionBrewOutcome brew_outcome = potion_brewing_system.update(component_storage);
        potion_ui_system.update(component_storage, blackboard);
        if (brew_outcome == PotionBrewOutcome::Lose) {
            show_lose();
        } else if (brew_outcome == PotionBrewOutcome::Win) {
            show_win();
        } else if (brew_outcome == PotionBrewOutcome::DayComplete) {
            show_day_complete();
        }

        // Capture step_requested before simulation clears it (for timer logic)
        bool step_executed = step_requested;

        // Determine if this frame is a dump or trace frame
        uint64_t frame_for_dump_trace = timer.get_frame_count();
        // Frame-number-driven matching OR an interactive J/T capture armed this frame.
        bool is_dump_frame = (dump_trace_enabled &&
            std::find(opts.dump_frames.begin(), opts.dump_frames.end(), frame_for_dump_trace) != opts.dump_frames.end())
            || force_dump_this_step;
        bool is_trace_frame = (dump_trace_enabled &&
            std::find(opts.trace_frames.begin(), opts.trace_frames.end(), frame_for_dump_trace) != opts.trace_frames.end())
            || force_trace_this_step;

        // Refresh entity mapper before dump/trace so ALL active entities are captured
        if ((is_dump_frame || is_trace_frame) && ent_mapper) {
            ent_mapper = std::make_unique<EntityMapperAdapter>();
            auto all_entities = component_storage.entities_with_component<Position>();
            std::sort(all_entities.begin(), all_entities.end());
            for (int i = 0; i < static_cast<int>(all_entities.size()); ++i) {
                ent_mapper->map(i, all_entities[i]);
            }
            json_serializer = std::make_unique<engine::debug::JSONSerializer>(
                *prop_accessor, *introspector, *ent_mapper, bb_accessor.get());
        }

        // Simulation systems — skipped when paused, unless stepping
        if (!debug_paused || step_requested) {
            // Override delta_time for step frames (deterministic)
            if (step_requested) {
                blackboard.set("delta_time", step_delta_time(60.0));
            }

            // --- Frame trace logic ---
            if (is_trace_frame) {
                // Create trace subdirectory
                std::ostringstream trace_dir_ss;
                trace_dir_ss << log_dir << "/trace-"
                             << std::setw(6) << std::setfill('0') << frame_for_dump_trace;
                std::string trace_dir = trace_dir_ss.str();
                std::filesystem::create_directories(trace_dir);

                // Write 00-before.json (state before any systems)
                {
                    std::string json = json_serializer->serialize_state(
                        frame_for_dump_trace, "game", "080-gem-crush", "before", component_storage);
                    std::ofstream out(trace_dir + "/00-before.json");
                    out << json;
                }

                // Before screen dump: render and capture the pre-trace frame.
                render_scene();
                capture_bmp(trace_dir + "/00-before-screenshot.bmp");

                // System names and execution lambdas (matching simulation order)
                struct SystemStep {
                    std::string name;
                    std::function<void()> run;
                };

                std::vector<SystemStep> system_steps = {
                    {"RotationSystem", [&]() {
                        rotation_system.update(component_storage, blackboard);
                    }},
                    {"MovementSystem", [&]() {
                        movement_system.update(component_storage, blackboard);
                    }},
                    {"WrapSystem", [&]() {
                        wrap_system.update(component_storage, blackboard);
                    }},
                    {"CollisionSystem", [&]() {
                        collision_system.update(component_storage, blackboard);
                    }},
                    {"LifetimeSystem", [&]() {
                        lifetime_system.update(component_storage, blackboard);
                    }},
                    {"Match3InputSystem", [&]() {
                        match3_input_system.update(component_storage, blackboard);
                    }},
                    {"MatchDetectionSystem", [&]() {
                        match_detection_system.update(component_storage, blackboard);
                    }},
                    {"ScriptSystem", [&]() {
                        // gem_highlight.lua — match-highlight controller (Lua)
                        script_system.update(component_storage, entity_manager, blackboard);
                    }},
                    {"BoardShuffleSystem", [&]() {
                        board_shuffle_system.update(component_storage, blackboard);
                    }},
                    {"BoardUpdateSystem", [&]() {
                        board_update_system.update(component_storage, blackboard);
                    }},
                    {"GameStateSystem", [&]() {
                        game_state_system.update(component_storage, blackboard);
                        advance_level_if_complete(entity_manager, component_storage,
                            blackboard, game_state_system, block_spawn_system);
                    }},
                    {"DestroyMarkedEntities", [&]() {
                        destroy_marked_entities(entity_manager, component_storage);
                    }},
                    {"BlockPhysicsSystem", [&]() {
                        block_physics_system.update(component_storage, blackboard);
                    }},
                    {"BlockSpawnUpdate", [&]() {
                        if (show_match3_board) {
                            block_spawn_system.update(entity_manager, component_storage, blackboard);
                        }
                    }},
                    {"AnimationStateSystem", [&]() {
                        animation_state_system.update(component_storage, blackboard);
                    }}
                };

                // Run each system individually with intermediate snapshots
                std::vector<std::string> system_names;
                for (size_t i = 0; i < system_steps.size(); ++i) {
                    system_steps[i].run();
                    system_names.push_back(system_steps[i].name);

                    // Write NN-SystemName.json
                    std::ostringstream step_filename;
                    step_filename << trace_dir << "/"
                                  << std::setw(2) << std::setfill('0') << (i + 1)
                                  << "-" << system_steps[i].name << ".json";
                    std::string json = json_serializer->serialize_state(
                        frame_for_dump_trace, "game", "080-gem-crush",
                        system_steps[i].name, component_storage);
                    std::ofstream out(step_filename.str());
                    out << json;
                }

                // After screen dump: render and capture the post-trace frame.
                render_scene();
                capture_bmp(trace_dir + "/zz-after-screenshot.bmp");

                // Write summary.json
                size_t total_files = system_steps.size() + 2;  // before + per-system + summary
                std::string summary = json_serializer->serialize_trace_summary(
                    frame_for_dump_trace, "game", "080-gem-crush",
                    system_names, total_files,
                    current_timestamp());
                {
                    std::ofstream out(trace_dir + "/summary.json");
                    out << summary;
                }

                if (opts.verbose) {
                    std::cout << "  [Trace] Frame " << frame_for_dump_trace
                              << " → " << trace_dir << std::endl;
                }
            }
            // --- Frame dump logic ---
            else if (is_dump_frame) {
                // Zero-padded six-digit frame string, matching the JSON dump names
                // below — reused for the screenshot pair so they always agree.
                std::ostringstream frame6_ss;
                frame6_ss << std::setw(6) << std::setfill('0') << frame_for_dump_trace;
                const std::string frame6 = frame6_ss.str();

                // Serialize before-state
                std::string before_json = json_serializer->serialize_state(
                    frame_for_dump_trace, "game", "080-gem-crush", "before", component_storage);

                // BEFORE executing the frame: screen dump of the pre-step frame.
                render_scene();
                capture_bmp(log_dir + "/" + frame6 + "-before-screenshot.bmp");

                // Run all simulation systems normally
                rotation_system.update(component_storage, blackboard);
                movement_system.update(component_storage, blackboard);
                wrap_system.update(component_storage, blackboard);
                collision_system.update(component_storage, blackboard);
                lifetime_system.update(component_storage, blackboard);
                match3_input_system.update(component_storage, blackboard);
                match_detection_system.update(component_storage, blackboard);
                // gem_highlight.lua highlight controller, after MatchDetectionSystem
                script_system.update(component_storage, entity_manager, blackboard);
                board_shuffle_system.update(component_storage, blackboard);
                board_update_system.update(component_storage, blackboard);
                game_state_system.update(component_storage, blackboard);
                advance_level_if_complete(entity_manager, component_storage,
                    blackboard, game_state_system, block_spawn_system);
                destroy_marked_entities(entity_manager, component_storage);
                block_physics_system.update(component_storage, blackboard);
                if (show_match3_board) {
                    block_spawn_system.update(entity_manager, component_storage, blackboard);
                }
                animation_state_system.update(component_storage, blackboard);

                // Serialize after-state
                std::string after_json = json_serializer->serialize_state(
                    frame_for_dump_trace, "game", "080-gem-crush", "after", component_storage);

                // Write both files to log directory (6-digit zero-padded)
                std::ostringstream before_path, after_path;
                before_path << log_dir << "/"
                            << std::setw(6) << std::setfill('0') << frame_for_dump_trace
                            << "-before.json";
                after_path << log_dir << "/"
                           << std::setw(6) << std::setfill('0') << frame_for_dump_trace
                           << "-after.json";
                {
                    std::ofstream out(before_path.str());
                    out << before_json;
                }
                {
                    std::ofstream out(after_path.str());
                    out << after_json;
                }

                // AFTER executing the frame: screen dump of the post-step frame.
                render_scene();
                capture_bmp(log_dir + "/" + frame6 + "-after-screenshot.bmp");

                if (opts.verbose) {
                    std::cout << "  [Dump] Frame " << frame_for_dump_trace
                              << " → " << before_path.str() << ", " << after_path.str() << std::endl;
                }
            }
            // --- Normal simulation (no dump/trace) ---
            else {
                // 1. Apply angular velocity to angle
                rotation_system.update(component_storage, blackboard);

                // 2. Update positions based on velocity and delta_time
                movement_system.update(component_storage, blackboard);

                // 3. Wrap entities at world boundaries
                wrap_system.update(component_storage, blackboard);

                // 4. Collision detection
                collision_system.update(component_storage, blackboard);

                // 5. Decrement lifetimes, mark expired entities
                lifetime_system.update(component_storage, blackboard);

                // 6. Match3 input — convert mouse click to gem selection
                match3_input_system.update(component_storage, blackboard);

                // 7. Match detection — find connected regions of 3+ same-colored blocks
                match_detection_system.update(component_storage, blackboard);

                // 7.5. Match highlight (Lua) — gem_highlight.lua toggles matched-gem
                //      animation via ScriptSystem. Runs here, after MatchDetectionSystem,
                //      so it sees the current frame's Matched tags.
                script_system.update(component_storage, entity_manager, blackboard);

                // 7.6. Board shuffle — detect no-match deadlock, wiggle + reshuffle
                board_shuffle_system.update(component_storage, blackboard);

                // 9. Board update — process clicked match groups, compute score, destroy
                board_update_system.update(component_storage, blackboard);

                // 10. Game state — track moves, objectives, state transitions
                game_state_system.update(component_storage, blackboard);

                // 10.5. Advance to the next level (and respawn) when complete
                advance_level_if_complete(entity_manager, component_storage,
                    blackboard, game_state_system, block_spawn_system);

                // 11. Destroy entities marked with DestroyRequest
                destroy_marked_entities(entity_manager, component_storage);

                // 12. Block physics — detect gaps, animate falling, land blocks
                block_physics_system.update(component_storage, blackboard);

                // 13. Spawn new gems at empty top rows
                if (show_match3_board) {
                    block_spawn_system.update(entity_manager, component_storage, blackboard);
                }
            }

            // Clear step flag after simulation completes
            if (step_requested) {
                apply_step_complete(step_requested, debug_paused);
            }

            // Clear interactive capture flags — one-shot per J/T press.
            force_dump_this_step = false;
            force_trace_this_step = false;
        }

        // Always-run systems (camera, rendering, HUD) — execute every frame
        // Animation state machine — update Animation params from named states (always runs)
        animation_state_system.update(component_storage, blackboard);

        // Animation frame advancement — advance current_frame based on delta_time (always runs)
        animation_system.update(component_storage, blackboard);

        // Grid-to-world position update (runs every frame, including when paused)
        grid_render_system.update(component_storage, blackboard);

        // HUD text update — format Blackboard game state into HUD entity text
        hud_update_system.update(component_storage, blackboard);

        // CameraControlSystem for debug zoom/pan (+/-, WASD)
        camera_control_system.update(blackboard);

        // Render frame (camera + scene + HUD). Shared with the debug before/after
        // screen captures via render_scene() so the display and captures never diverge.
        render_scene();

        // Screenshot capture BEFORE present — after present, the back buffer
        // contents are undefined (the swap chain has rotated to a new buffer)
        // and SDL_RenderReadPixels would return stale data from a previous frame.
        if (!opts.screenshot_frames.empty()) {
            uint64_t cur = timer.get_frame_count();
            if (std::find(opts.screenshot_frames.begin(),
                          opts.screenshot_frames.end(), cur)
                    != opts.screenshot_frames.end()) {
                blackboard.set("screenshot_frame", cur);
            }
        }
        screenshot_system.update(blackboard);

        render_system.present();

        // Conditional timer end-frame
        if (!debug_paused || step_executed) {
            timer.end_frame();
        } else {
            timer.end_frame_no_advance();
        }
        timer.update_blackboard(blackboard);

        // Stop-frame check
        if (opts.stop_frame.has_value() &&
            timer.get_frame_count() >= opts.stop_frame.value()) {
            running = false;
        }

        // Verbose per-frame logging
        if (opts.verbose) {
            std::cout << "[Frame " << timer.get_frame_count() << "] "
                      << "dt=" << std::fixed << std::setprecision(6)
                      << blackboard.get_or<double>("delta_time", 0.0)
                      << " fps=" << std::fixed << std::setprecision(1)
                      << timer.get_fps()
                      << " paused=" << (debug_paused ? "true" : "false")
                      << std::endl;
        }
    }

    // Cleanup
    std::cout << std::endl;
    std::cout << "Shutting down..." << std::endl;
    std::cout << "  Total frames: " << timer.get_frame_count() << std::endl;
    std::cout << "  Final FPS: " << timer.get_fps() << std::endl;

    // Destroy SDL-backed resources BEFORE quitting the subsystems so every
    // deleter (SDL_DestroyTexture/TTF_CloseFont via ResourceManager, then
    // SDL_DestroyRenderer/SDL_DestroyWindow via the smart pointers) runs while
    // SDL/TTF are still initialized.
    // Order: resource_manager → renderer → window → TTF_Quit → SDL_Quit.
    resource_manager_ptr.reset();
    renderer.reset();
    window.reset();
    TTF_Quit();
    SDL_Quit();

    return 0;
}
