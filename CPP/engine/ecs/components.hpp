#ifndef COMPONENTS_HPP
#define COMPONENTS_HPP

#include <cstdint>
#include <array>
#include <limits>
#include <string>
#include <vector>
#include <SDL3/SDL.h>

/**
 * Entity type alias
 * 
 * In ECS architecture, an entity is simply a unique identifier (ID) that represents
 * a game object. Entities themselves have no data or behavior - they're just IDs
 * that components can be attached to.
 * 
 * Using uint32_t allows for over 4 billion unique entities, which is more than
 * sufficient for educational purposes and most games.
 */
using Entity = uint32_t;

/**
 * Position component
 * 
 * Represents the 2D location of an entity in pixel coordinates.
 * This is pure data with no behavior - the component only stores where
 * something is, not how it moves or what it does.
 * 
 * In ECS, components are just data structures. Systems (like RenderSystem)
 * read this data to perform operations.
 */
struct Position {
    float x;  // X coordinate in pixels (horizontal position)
    float y;  // Y coordinate in pixels (vertical position)
};

/**
 * Size component
 * 
 * Represents the 2D dimensions of an entity in pixels.
 * Used by the render system to determine how large to draw an entity.
 * 
 * Like all components, this is pure data - it describes what size something is,
 * not how it scales or resizes.
 */
struct Size {
    float width;   // Width in pixels
    float height;  // Height in pixels
};

/**
 * Color component
 * 
 * Represents the RGBA color of an entity.
 * Each channel (red, green, blue, alpha) ranges from 0-255.
 * 
 * - r, g, b: Color channels (0 = none of that color, 255 = full intensity)
 * - a: Alpha channel for transparency (0 = fully transparent, 255 = fully opaque)
 * 
 * Using uint8_t matches SDL3's color representation, avoiding conversions
 * when passing colors to SDL rendering functions.
 */
struct Color {
    uint8_t r;  // Red channel (0-255)
    uint8_t g;  // Green channel (0-255)
    uint8_t b;  // Blue channel (0-255)
    uint8_t a;  // Alpha channel (0-255, 255 = fully opaque)
};

/**
 * RenderLayer component
 *
 * Controls draw order independently of entity creation order. Lower layers
 * render first, making them suitable for UI backgrounds behind sprites.
 */
struct RenderLayer {
    int value = 0;
};

/**
 * Input component
 * 
 * Tracks keyboard input state for arrow keys.
 * This component stores boolean flags indicating which arrow keys are currently pressed.
 * 
 * In ECS, input state is stored as a component rather than global variables,
 * which makes it testable, supports multiple players, and follows ECS principles.
 * 
 * The InputSystem updates these flags based on SDL keyboard events.
 */
struct Input {
    bool up = false;     // True when UP arrow key is pressed
    bool down = false;   // True when DOWN arrow key is pressed
    bool left = false;   // True when LEFT arrow key is pressed
    bool right = false;  // True when RIGHT arrow key is pressed
    bool fire = false;   // True when SPACE key is pressed
};

/**
 * Velocity component
 * 
 * Represents movement speed in pixels per second.
 * This component stores the rate of change of position, not the position itself.
 * 
 * Units are pixels/second to enable frame-rate independent movement.
 * The MovementSystem uses velocity and delta_time to update position:
 *   position += velocity * delta_time
 * 
 * Positive dx moves right, negative dx moves left.
 * Positive dy moves up (bottom-left origin), negative dy moves down.
 */
struct Velocity {
    float dx = 0.0f;  // X velocity in pixels per second
    float dy = 0.0f;  // Y velocity in pixels per second
};

/**
 * Images component
 * 
 * Associates an entity with one or more texture files for rendering.
 * Filenames are resolved by the ResourceManager relative to the assets directory.
 * The active_index selects which texture is currently displayed.
 * When present, the RenderSystem renders a texture instead of a colored rectangle.
 */
struct Images {
    std::vector<std::string> filenames;  // Texture filenames, e.g. {"explorer.png"}
    size_t active_index = 0;             // Index into filenames for the current texture

    const std::string& active_filename() const {
        return filenames.at(active_index);
    }
};

/**
 * Text component
 *
 * Stores text rendering parameters for HUD entities.
 * When paired with a ScreenPosition component, the HUDSystem renders
 * this text at the specified screen-space location.
 */
struct Text {
    std::string content;                              // Text string to render
    std::string font_name = "default.ttf";            // Font filename resolved by ResourceManager
    float font_size = 24.0f;                          // Font point size (SDL3_ttf uses float)
    SDL_Color color = {255, 255, 255, 255};           // RGBA color (default: white, fully opaque)
};

/**
 * ScreenPosition component
 *
 * Stores screen-space coordinates using the bottom-left origin.
 * Distinct from Position (world-space) — ScreenPosition is for HUD elements
 * that are fixed to the screen regardless of camera movement.
 *
 * y=0 is the bottom of the screen, y increases upward.
 */
struct ScreenPosition {
    float x;  // Horizontal screen-space coordinate
    float y;  // Vertical screen-space coordinate (bottom-left origin)
};

/**
 * Rotation component
 *
 * Stores orientation and rotational speed for an entity.
 * The angle is measured in radians and angular_velocity in radians per second.
 * A RotationSystem (added in a later spec) will update angle each frame:
 *   angle += angular_velocity * delta_time
 */
struct Rotation {
    float angle = 0.0f;            // Orientation in radians
    float angular_velocity = 0.0f; // Rotational speed in radians/second
};

/**
 * Collider component
 *
 * Stores axis-aligned bounding box dimensions and collision filtering data.
 * The width and height define the AABB in world units.
 * The layer field identifies which collision group this entity belongs to,
 * and the mask field identifies which layers this entity can collide with.
 *
 * Collision filtering uses bitwise comparison: two entities can collide
 * when (a.layer & b.mask) != 0 && (b.layer & a.mask) != 0.
 */
struct Collider {
    float width;          // AABB width in world units
    float height;         // AABB height in world units
    uint8_t layer = 0;   // Collision layer this entity belongs to
    uint8_t mask = 0;    // Collision layers this entity can collide with
};

/**
 * CircleCollider component
 *
 * Stores a collision circle for narrow phase detection. The circle center
 * in world space is (Position.x + offset_x + radius, Position.y + offset_y + radius)
 * — the center of the entity's bounding square.
 *
 * Entities with CircleCollider MUST also have a Collider component for
 * layer/mask data. The broad phase AABB for circle entities is a square
 * with bottom-left at (Position.x + offset_x, Position.y + offset_y)
 * and side length 2 * radius.
 */
struct CircleCollider {
    float radius;
    float offset_x = 0.0f;
    float offset_y = 0.0f;
};

/**
 * OBBCollider component
 *
 * Stores an oriented bounding box defined by half-extents. The OBB's
 * rotation angle is read from the entity's Rotation component.
 *
 * OBB center in world space: (Position.x + half_width, Position.y + half_height)
 *
 * Entities with OBBCollider MUST also have a Collider component for
 * layer/mask data and a Rotation component for orientation.
 *
 * OBBCollider takes precedence over CircleCollider for broad phase
 * AABB computation and narrow phase dispatch.
 *
 * Broad phase AABB (Max-AABB): a square centered on the OBB center
 * with half-extent sqrt(half_width² + half_height²). This AABB fully
 * contains the OBB at any rotation angle.
 */
struct OBBCollider {
    float half_width;
    float half_height;
};

/**
 * Lifetime component
 *
 * Stores a countdown timer in seconds. A LifetimeSystem (added in a later spec)
 * will decrement remaining each frame and attach a DestroyRequest when it
 * reaches zero, causing the entity to be cleaned up by the destruction pipeline.
 */
struct Lifetime {
    float remaining = 0.0f;  // Seconds until destruction
};

/**
 * WrapAround tag component
 *
 * Empty marker struct. When present on an entity, a WrapAroundSystem
 * (added in a later spec) will teleport the entity to the opposite
 * screen edge when it moves beyond the boundary.
 *
 * Tag components have no data fields — their presence or absence on an
 * entity is the only information they carry.
 */
struct WrapAround {};

/**
 * DestroyRequest tag component
 *
 * Empty marker struct. Any system can attach a DestroyRequest to an entity
 * during a frame to schedule it for deferred destruction. The destruction
 * pipeline runs at the end of each frame, removes all components from
 * marked entities, and recycles their IDs via EntityManager.
 *
 * Using deferred destruction avoids iterator invalidation — systems can
 * safely mark entities for removal while iterating component maps.
 */
struct DestroyRequest {};

/**
 * CollidedWith component
 *
 * Stores the list of entities that collided with this entity during the
 * current frame. The CollisionSystem populates this component each frame
 * after running collision detection — it clears all existing CollidedWith
 * components first, then writes fresh results.
 *
 * Downstream systems query collision data via has_component<CollidedWith>()
 * and get_component<CollidedWith>() instead of reading from the Blackboard.
 */
struct CollidedWith {
    std::vector<Entity> entities;  // IDs of all entities this entity collided with
};

/**
 * Script component
 *
 * Associates a Lua script file with an entity. The filename is relative
 * to the assets directory. The initialized flag tracks whether on_init
 * has been called — ScriptSystem sets it to true after the first update.
 */
struct Script {
    std::string filename;       // Path to .lua file relative to assets dir
    bool initialized = false;   // True after on_init has been called
};

/**
 * SpriteSheet component
 *
 * Associates an entity with a texture atlas and describes the atlas grid
 * layout. The RenderSystem uses this to calculate a source rectangle for
 * rendering a single frame from the atlas.
 *
 * Frame indexing: frames are numbered left-to-right, top-to-bottom,
 * starting from 0. Frame 0 is the top-left cell of the grid.
 *
 * The Animation component (spec 080-03) will drive current_frame changes.
 * For this spec, current_frame defaults to 0 and can be set manually.
 */
struct SpriteSheet {
    std::string atlas_filename;   // Atlas image filename (resolved by ResourceManager)
    int frame_width = 0;          // Width of each frame in pixels
    int frame_height = 0;         // Height of each frame in pixels
    int columns = 1;              // Number of columns in the atlas grid
    int total_frames = 1;         // Total number of valid frames
    int current_frame = 0;        // Currently selected frame index (0-based)
};

/**
 * Animation component
 *
 * Describes a time-based frame animation sequence within a texture atlas.
 * The AnimationSystem advances current_frame based on delta_time and writes
 * it to SpriteSheet.current_frame each tick.
 *
 * Frame sequence: frames start_frame through start_frame + frame_count - 1.
 * Looping animations wrap from the last frame back to start_frame.
 * One-shot animations stop on the last frame and set finished = true.
 */
struct Animation {
    int current_frame = 0;        // Frame index currently selected for rendering
    int start_frame = 0;          // First frame index of the animation sequence
    int frame_count = 1;          // Number of frames in the sequence
    float frame_duration = 0.1f;  // Seconds each frame is displayed before advancing
    float elapsed = 0.0f;         // Time accumulated since last frame change
    bool looping = true;          // Whether to wrap back to start_frame after last frame
    bool playing = true;          // Whether the animation is currently advancing
    bool finished = false;        // True when a one-shot animation has completed
};

/**
 * GridPosition component
 *
 * Stores the logical grid coordinates and a floating-point visual row for
 * smooth falling interpolation. Row 0 is the bottom row (matching the
 * engine's bottom-left coordinate system). The GridRenderSystem converts
 * (col, visual_row) to world-space Position each frame.
 *
 * During normal state, visual_row == row. During falling animation,
 * visual_row interpolates smoothly toward the target row.
 */
struct GridPosition {
    int col = 0;              // Grid column (0-based)
    int row = 0;              // Grid row (0-based, 0 = bottom)
    float visual_row = 0.0f;  // Interpolated row for smooth falling
};

/**
 * BlockType component
 *
 * Identifies the gem type for a grid block entity. The gem_color string
 * matches one of the color names from the GameData.json gem_colors list.
 * The color_index maps to an atlas row for sprite rendering.
 */
struct BlockType {
    std::string gem_color;      // "red", "blue", "green", etc.
    int color_index = 0;        // Zero-based index into atlas rows
    bool is_selected = false;   // Player has selected this gem
};

/**
 * Matched tag component
 *
 * Empty marker struct. When present on an entity, it indicates the gem
 * is part of a match group and should be removed. Follows the same
 * tag-component pattern as WrapAround and DestroyRequest.
 */
struct Matched {};

/**
 * Falling component
 *
 * Stores falling animation state for a gem that is dropping to fill
 * a gap. The target_row is the destination grid row, and speed is
 * the falling rate in cells per second.
 */
struct Falling {
    int target_row = 0;    // Destination row
    float speed = 8.0f;    // Cells per second
};

/**
 * AnimationState component
 *
 * Manages named animation states and transitions. Game systems set
 * current_state to trigger animation changes (e.g., "idle", "highlighted",
 * "destroying", "spawning"). The AnimationStateSystem detects state changes
 * and updates the Animation component parameters from data-driven definitions.
 *
 * State change detection: when current_state != previous_state, the
 * AnimationStateSystem looks up the new state's Animation parameters
 * from the Blackboard and applies them.
 */
struct AnimationState {
    std::string current_state = "idle";   // Named animation state
    std::string previous_state = "";      // Previous state for change detection
    bool state_changed = false;           // True on the frame a transition was processed
};

// ---------------------------------------------------------------------------
// Potion Witch gameplay components
// ---------------------------------------------------------------------------

constexpr Entity POTION_NO_ENTITY = std::numeric_limits<Entity>::max();

/** Gameplay inventory data attached to an ingredient-card entity. */
struct PotionIngredient {
    std::string name;
    std::string image_filename;
    int stock = 0;
    Entity count_label = POTION_NO_ENTITY;
};

/** Gameplay data attached to a fairy's potion-request card entity. */
struct PotionRequest {
    int slot = 0;
    Entity fairy = POTION_NO_ENTITY;
    Entity request_label = POTION_NO_ENTITY;
    std::string potion_name;
    std::vector<std::array<Entity, 2>> recipe_options;
    bool active = false;
    bool completed = false;
};

/** Singleton cauldron-selection state and references to its ECS presentation. */
struct PotionCauldron {
    std::vector<Entity> selected_ingredients;
    Entity selected_label = POTION_NO_ENTITY;
    Entity status_label = POTION_NO_ENTITY;
    std::array<Entity, 2> selected_icons {POTION_NO_ENTITY, POTION_NO_ENTITY};
    Entity highlighted_request = POTION_NO_ENTITY;
    std::string status = "Pick up to two ingredients.";
    bool brew_requested = false;
};

/** Singleton state for the active data-driven Potion Witch day. */
struct PotionDayState {
    int current_day = 0;
    int card_variation = 0;
    int active_request_count = 0;
};

enum class PotionAction {
    Clear,
    Brew
};

/** Marks a UI card entity as a Potion Witch action button. */
struct PotionActionButton {
    PotionAction action = PotionAction::Clear;
};

#endif // COMPONENTS_HPP
