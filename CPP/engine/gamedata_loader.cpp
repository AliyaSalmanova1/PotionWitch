#include "engine/gamedata_loader.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <stdexcept>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Helper: parse a single entity's "components" object and attach to ECS
// ---------------------------------------------------------------------------
static void parse_components(const json& components_obj,
                             Entity entity,
                             ComponentStorage& component_storage) {
    for (auto& [key, value] : components_obj.items()) {
        if (key == "position") {
            component_storage.add_component<Position>(entity, Position{
                value["x"].get<float>(),
                value["y"].get<float>()
            });
        } else if (key == "size") {
            component_storage.add_component<Size>(entity, Size{
                value["width"].get<float>(),
                value["height"].get<float>()
            });
        } else if (key == "color") {
            component_storage.add_component<Color>(entity, Color{
                value["r"].get<uint8_t>(),
                value["g"].get<uint8_t>(),
                value["b"].get<uint8_t>(),
                value["a"].get<uint8_t>()
            });
        } else if (key == "velocity") {
            component_storage.add_component<Velocity>(entity, Velocity{
                value["dx"].get<float>(),
                value["dy"].get<float>()
            });
        } else if (key == "input") {
            component_storage.add_component<Input>(entity, Input{});
        } else if (key == "images") {
            component_storage.add_component<Images>(entity, Images{
                value["names"].get<std::vector<std::string>>(),
                value["active_index"].get<size_t>()
            });
        } else if (key == "text") {
            auto& color_obj = value["color"];
            SDL_Color sdl_color{
                color_obj["r"].get<uint8_t>(),
                color_obj["g"].get<uint8_t>(),
                color_obj["b"].get<uint8_t>(),
                color_obj["a"].get<uint8_t>()
            };
            component_storage.add_component<Text>(entity, Text{
                value["content"].get<std::string>(),
                value["font_name"].get<std::string>(),
                value["font_size"].get<float>(),
                sdl_color
            });
        } else if (key == "screen_position") {
            component_storage.add_component<ScreenPosition>(entity, ScreenPosition{
                value["x"].get<float>(),
                value["y"].get<float>()
            });
        } else if (key == "script") {
            component_storage.add_component<Script>(entity, Script{
                value["filename"].get<std::string>(),
                false
            });
        } else if (key == "collider") {
            component_storage.add_component<Collider>(entity, Collider{
                value["width"].get<float>(),
                value["height"].get<float>(),
                value.value("layer", static_cast<uint8_t>(0)),
                value.value("mask", static_cast<uint8_t>(0))
            });
        }
        // Unrecognized keys are silently skipped
    }
}

// ---------------------------------------------------------------------------
// Helper: process an entity array ("entities" or "hud_entities")
// ---------------------------------------------------------------------------
static void process_entity_array(const json& arr,
                                 const std::string& array_name,
                                 EntityManager& entity_manager,
                                 ComponentStorage& component_storage,
                                 Blackboard& blackboard) {
    for (size_t i = 0; i < arr.size(); ++i) {
        const auto& element = arr[i];

        if (!element.contains("id")) {
            throw std::runtime_error(
                "Entity at index " + std::to_string(i) +
                " in '" + array_name + "' is missing 'id' field");
        }

        std::string id = element["id"].get<std::string>();
        Entity entity = entity_manager.create_entity();
        blackboard.set<Entity>("entity.id." + id, entity);

        if (element.contains("components")) {
            parse_components(element["components"], entity, component_storage);
        }
    }
}

// ---------------------------------------------------------------------------
// load_game_data
// ---------------------------------------------------------------------------
void load_game_data(const std::string& file_path,
                    EntityManager& entity_manager,
                    ComponentStorage& component_storage,
                    Blackboard& blackboard) {
    // 1. Read file
    std::ifstream file(file_path);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open file: " + file_path);
    }

    // 2. Parse JSON
    json data;
    try {
        data = json::parse(file);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(std::string("JSON parse error: ") + e.what());
    }

    // 3. Window configuration
    if (data.contains("window")) {
        const auto& win = data["window"];
        blackboard.set<int>("window_width", win["width"].get<int>());
        blackboard.set<int>("window_height", win["height"].get<int>());
    }

    // 4. Camera configuration (defaults if absent)
    if (data.contains("camera")) {
        const auto& cam = data["camera"];
        blackboard.set<float>("camera.lookat.x", cam.value("lookat_x", 0.0f));
        blackboard.set<float>("camera.lookat.y", cam.value("lookat_y", 0.0f));
        blackboard.set<float>("camera.zoom", cam.value("zoom", 1.0f));
    } else {
        blackboard.set<float>("camera.lookat.x", 0.0f);
        blackboard.set<float>("camera.lookat.y", 0.0f);
        blackboard.set<float>("camera.zoom", 1.0f);
    }

    // 4.5 World bounds (optional — used for debug border rendering)
    if (data.contains("world")) {
        const auto& world = data["world"];
        blackboard.set<float>("world.x", world.value("x", 0.0f));
        blackboard.set<float>("world.y", world.value("y", 0.0f));
        blackboard.set<float>("world.width", world.value("width", 0.0f));
        blackboard.set<float>("world.height", world.value("height", 0.0f));
    }

    // 4.6 Debug configuration (optional)
    if (data.contains("debug")) {
        const auto& debug = data["debug"];
        blackboard.set<int>("debug.overlay_alpha", debug.value("overlay_alpha", 128));
    }

    // 4.7 Grid configuration (optional)
    if (data.contains("grid")) {
        const auto& grid = data["grid"];
        blackboard.set<int>("grid.rows", grid["rows"].get<int>());
        blackboard.set<int>("grid.cols", grid["cols"].get<int>());
        blackboard.set<int>("grid.cell_size", grid["cell_size"].get<int>());
        blackboard.set<float>("grid.offset_x", grid["offset_x"].get<float>());
        blackboard.set<float>("grid.offset_y", grid["offset_y"].get<float>());
        if (grid.contains("gem_colors")) {
            blackboard.set<std::vector<std::string>>(
                "grid.gem_colors",
                grid["gem_colors"].get<std::vector<std::string>>());
        }
    }

    // 4.8 Atlas configuration (optional)
    if (data.contains("atlas")) {
        const auto& atlas = data["atlas"];
        blackboard.set<std::string>("atlas.filename", atlas["filename"].get<std::string>());
        blackboard.set<int>("atlas.frame_width", atlas["frame_width"].get<int>());
        blackboard.set<int>("atlas.frame_height", atlas["frame_height"].get<int>());
        blackboard.set<int>("atlas.columns", atlas["columns"].get<int>());
    }

    // 4.9 Scoring configuration (optional)
    if (data.contains("scoring")) {
        const auto& scoring = data["scoring"];
        blackboard.set<int>("scoring.3_match", scoring["3_match"].get<int>());
        blackboard.set<int>("scoring.4_match", scoring["4_match"].get<int>());
        blackboard.set<int>("scoring.5_match", scoring["5_match"].get<int>());
        blackboard.set<int>("scoring.6_match", scoring["6_match"].get<int>());
        blackboard.set<int>("scoring.7_match", scoring["7_match"].get<int>());
    }

    // 4.10 Physics configuration (optional)
    if (data.contains("physics")) {
        const auto& physics = data["physics"];
        blackboard.set<float>("physics.fall_speed", physics["fall_speed"].get<float>());
    }

    // 4.11 Levels configuration (optional)
    if (data.contains("levels")) {
        const auto& levels = data["levels"];
        for (auto& [level_num, level_obj] : levels.items()) {
            std::string prefix = "levels." + level_num;
            blackboard.set<std::string>(prefix + ".name", level_obj["name"].get<std::string>());
            blackboard.set<int>(prefix + ".moves", level_obj["moves"].get<int>());

            if (level_obj.contains("objectives")) {
                const auto& objectives = level_obj["objectives"];
                blackboard.set<int>(prefix + ".objective_count", static_cast<int>(objectives.size()));
                for (size_t i = 0; i < objectives.size(); ++i) {
                    std::string obj_prefix = prefix + ".objective." + std::to_string(i);
                    blackboard.set<std::string>(obj_prefix + ".type",
                        objectives[i]["type"].get<std::string>());
                    blackboard.set<int>(obj_prefix + ".target",
                        objectives[i]["target"].get<int>());
                }
            } else {
                blackboard.set<int>(prefix + ".objective_count", 0);
            }
        }
    }

    // 4.12 Animation definitions (optional)
    if (data.contains("animation_definitions")) {
        const auto& anim_defs = data["animation_definitions"];
        for (auto& [gem_id, states_obj] : anim_defs.items()) {
            for (auto& [state_name, params] : states_obj.items()) {
                std::string prefix = "anim_def." + gem_id + "." + state_name;
                blackboard.set<int>(prefix + ".start_frame", params["start_frame"].get<int>());
                blackboard.set<int>(prefix + ".frame_count", params["frame_count"].get<int>());
                blackboard.set<float>(prefix + ".frame_duration", params["frame_duration"].get<float>());
                blackboard.set<bool>(prefix + ".looping", params["looping"].get<bool>());
            }
        }
    }

    // 4.12b Per-color initial animation state (optional).
    // Maps a gem color id -> the AnimationState name a gem of that color STARTS
    // in (resolved once at spawn). BlockSpawnSystem reads
    // anim_def.gem_<color>.initial_state and defaults to "rotating" if absent.
    // This is the JSON hook that lets a color begin in a different (data-defined)
    // state without losing the "rotating" definition.
    if (data.contains("initial_animation_states")) {
        const auto& init_states = data["initial_animation_states"];
        for (auto& [gem_id, state_name] : init_states.items()) {
            if (state_name.is_string()) {
                blackboard.set<std::string>("anim_def." + gem_id + ".initial_state",
                                            state_name.get<std::string>());
            }
        }
    }

    // 4.13 Highlight configuration (optional).
    // Loaded key-by-key into highlight.* so any numeric key added in GameData.json
    // (e.g. unmatched_frame_duration) is available without touching the loader.
    if (data.contains("highlight")) {
        const auto& highlight = data["highlight"];
        for (auto& [key, value] : highlight.items()) {
            if (value.is_number()) {
                blackboard.set<float>("highlight." + key, value.get<float>());
            }
        }
    }

    // 4.14 Shuffle configuration (optional, with defaults)
    if (data.contains("shuffle")) {
        const auto& shuffle = data["shuffle"];
        blackboard.set<float>("shuffle.wiggle_seconds",
            shuffle.value("wiggle_seconds", 1.5f));
        blackboard.set<float>("shuffle.frame_duration",
            shuffle.value("frame_duration", 0.03f));
    } else {
        blackboard.set<float>("shuffle.wiggle_seconds", 1.5f);
        blackboard.set<float>("shuffle.frame_duration", 0.03f);
    }

    // 5. Entities
    if (data.contains("entities")) {
        process_entity_array(data["entities"], "entities",
                             entity_manager, component_storage, blackboard);
    }

    // 6. HUD entities
    if (data.contains("hud_entities")) {
        process_entity_array(data["hud_entities"], "hud_entities",
                             entity_manager, component_storage, blackboard);
    }

    // 7-11: Game-specific entity loading removed (Asteroids code stripped for Class-070)
    // Game-specific loaders (ship, bullet, asteroids, spawn, lives) are added
    // by each game's main.cpp or a game-specific loader, not the engine.
}

// ---------------------------------------------------------------------------
// serialize_game_data
// ---------------------------------------------------------------------------
std::string serialize_game_data(
    const ComponentStorage& component_storage,
    const Blackboard& blackboard,
    const std::vector<std::pair<std::string, Entity>>& entity_ids) {

    json root;

    // Window
    root["window"] = {
        {"width",  blackboard.get<int>("window_width")},
        {"height", blackboard.get<int>("window_height")}
    };

    // Camera
    root["camera"] = {
        {"lookat_x", blackboard.get<float>("camera.lookat.x")},
        {"lookat_y", blackboard.get<float>("camera.lookat.y")},
        {"zoom",     blackboard.get<float>("camera.zoom")}
    };

    json entities_arr = json::array();
    json hud_arr      = json::array();

    for (const auto& [id, entity] : entity_ids) {
        json entry;
        entry["id"] = id;
        json comps = json::object();

        // Determine if this is a HUD entity (has both Text and ScreenPosition)
        bool is_hud = component_storage.has_component<Text>(entity) &&
                      component_storage.has_component<ScreenPosition>(entity);

        // Position
        if (component_storage.has_component<Position>(entity)) {
            auto pos = component_storage.get_component<Position>(entity);
            comps["position"] = {{"x", pos->get().x}, {"y", pos->get().y}};
        }

        // Size
        if (component_storage.has_component<Size>(entity)) {
            auto sz = component_storage.get_component<Size>(entity);
            comps["size"] = {{"width", sz->get().width}, {"height", sz->get().height}};
        }

        // Color
        if (component_storage.has_component<Color>(entity)) {
            auto c = component_storage.get_component<Color>(entity);
            comps["color"] = {
                {"r", c->get().r}, {"g", c->get().g},
                {"b", c->get().b}, {"a", c->get().a}
            };
        }

        // Velocity
        if (component_storage.has_component<Velocity>(entity)) {
            auto v = component_storage.get_component<Velocity>(entity);
            comps["velocity"] = {{"dx", v->get().dx}, {"dy", v->get().dy}};
        }

        // Input
        if (component_storage.has_component<Input>(entity)) {
            comps["input"] = json::object();
        }

        // Images
        if (component_storage.has_component<Images>(entity)) {
            auto img = component_storage.get_component<Images>(entity);
            comps["images"] = {
                {"names",        img->get().filenames},
                {"active_index", img->get().active_index}
            };
        }

        // Text
        if (component_storage.has_component<Text>(entity)) {
            auto t = component_storage.get_component<Text>(entity);
            comps["text"] = {
                {"content",   t->get().content},
                {"font_name", t->get().font_name},
                {"font_size", t->get().font_size},
                {"color", {
                    {"r", t->get().color.r}, {"g", t->get().color.g},
                    {"b", t->get().color.b}, {"a", t->get().color.a}
                }}
            };
        }

        // ScreenPosition
        if (component_storage.has_component<ScreenPosition>(entity)) {
            auto sp = component_storage.get_component<ScreenPosition>(entity);
            comps["screen_position"] = {{"x", sp->get().x}, {"y", sp->get().y}};
        }

        entry["components"] = comps;

        if (is_hud) {
            hud_arr.push_back(entry);
        } else {
            entities_arr.push_back(entry);
        }
    }

    root["entities"]     = entities_arr;
    root["hud_entities"] = hud_arr;

    return root.dump(2);
}
