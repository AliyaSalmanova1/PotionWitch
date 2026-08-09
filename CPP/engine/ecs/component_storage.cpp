#include "component_storage.hpp"

// Template specializations for get_storage() - maps component types to storage maps

template<>
std::unordered_map<Entity, Position>& ComponentStorage::get_storage<Position>() {
    return positions_;
}

template<>
std::unordered_map<Entity, Size>& ComponentStorage::get_storage<Size>() {
    return sizes_;
}

template<>
std::unordered_map<Entity, Color>& ComponentStorage::get_storage<Color>() {
    return colors_;
}

template<>
std::unordered_map<Entity, RenderLayer>& ComponentStorage::get_storage<RenderLayer>() {
    return render_layers_;
}

template<>
const std::unordered_map<Entity, Position>& ComponentStorage::get_storage<Position>() const {
    return positions_;
}

template<>
const std::unordered_map<Entity, Size>& ComponentStorage::get_storage<Size>() const {
    return sizes_;
}

template<>
const std::unordered_map<Entity, Color>& ComponentStorage::get_storage<Color>() const {
    return colors_;
}

template<>
const std::unordered_map<Entity, RenderLayer>& ComponentStorage::get_storage<RenderLayer>() const {
    return render_layers_;
}

template<>
std::unordered_map<Entity, Input>& ComponentStorage::get_storage<Input>() {
    return inputs_;
}

template<>
const std::unordered_map<Entity, Input>& ComponentStorage::get_storage<Input>() const {
    return inputs_;
}

template<>
std::unordered_map<Entity, Velocity>& ComponentStorage::get_storage<Velocity>() {
    return velocities_;
}

template<>
const std::unordered_map<Entity, Velocity>& ComponentStorage::get_storage<Velocity>() const {
    return velocities_;
}

template<>
std::unordered_map<Entity, Images>& ComponentStorage::get_storage<Images>() {
    return images_;
}

template<>
const std::unordered_map<Entity, Images>& ComponentStorage::get_storage<Images>() const {
    return images_;
}

template<>
std::unordered_map<Entity, Text>& ComponentStorage::get_storage<Text>() {
    return texts_;
}

template<>
const std::unordered_map<Entity, Text>& ComponentStorage::get_storage<Text>() const {
    return texts_;
}

template<>
std::unordered_map<Entity, ScreenPosition>& ComponentStorage::get_storage<ScreenPosition>() {
    return screen_positions_;
}

template<>
const std::unordered_map<Entity, ScreenPosition>& ComponentStorage::get_storage<ScreenPosition>() const {
    return screen_positions_;
}

template<>
std::unordered_map<Entity, Rotation>& ComponentStorage::get_storage<Rotation>() {
    return rotations_;
}

template<>
const std::unordered_map<Entity, Rotation>& ComponentStorage::get_storage<Rotation>() const {
    return rotations_;
}

template<>
std::unordered_map<Entity, Collider>& ComponentStorage::get_storage<Collider>() {
    return colliders_;
}

template<>
const std::unordered_map<Entity, Collider>& ComponentStorage::get_storage<Collider>() const {
    return colliders_;
}

template<>
std::unordered_map<Entity, CircleCollider>& ComponentStorage::get_storage<CircleCollider>() {
    return circle_colliders_;
}

template<>
const std::unordered_map<Entity, CircleCollider>& ComponentStorage::get_storage<CircleCollider>() const {
    return circle_colliders_;
}

template<>
std::unordered_map<Entity, OBBCollider>& ComponentStorage::get_storage<OBBCollider>() {
    return obb_colliders_;
}

template<>
const std::unordered_map<Entity, OBBCollider>& ComponentStorage::get_storage<OBBCollider>() const {
    return obb_colliders_;
}

template<>
std::unordered_map<Entity, Lifetime>& ComponentStorage::get_storage<Lifetime>() {
    return lifetimes_;
}

template<>
const std::unordered_map<Entity, Lifetime>& ComponentStorage::get_storage<Lifetime>() const {
    return lifetimes_;
}

template<>
std::unordered_map<Entity, WrapAround>& ComponentStorage::get_storage<WrapAround>() {
    return wrap_arounds_;
}

template<>
const std::unordered_map<Entity, WrapAround>& ComponentStorage::get_storage<WrapAround>() const {
    return wrap_arounds_;
}

template<>
std::unordered_map<Entity, DestroyRequest>& ComponentStorage::get_storage<DestroyRequest>() {
    return destroy_requests_;
}

template<>
const std::unordered_map<Entity, DestroyRequest>& ComponentStorage::get_storage<DestroyRequest>() const {
    return destroy_requests_;
}

template<>
std::unordered_map<Entity, CollidedWith>& ComponentStorage::get_storage<CollidedWith>() {
    return collided_withs_;
}

template<>
const std::unordered_map<Entity, CollidedWith>& ComponentStorage::get_storage<CollidedWith>() const {
    return collided_withs_;
}

template<>
std::unordered_map<Entity, Script>& ComponentStorage::get_storage<Script>() {
    return scripts_;
}

template<>
const std::unordered_map<Entity, Script>& ComponentStorage::get_storage<Script>() const {
    return scripts_;
}

template<>
std::unordered_map<Entity, SpriteSheet>& ComponentStorage::get_storage<SpriteSheet>() {
    return sprite_sheets_;
}

template<>
const std::unordered_map<Entity, SpriteSheet>& ComponentStorage::get_storage<SpriteSheet>() const {
    return sprite_sheets_;
}

template<>
std::unordered_map<Entity, Animation>& ComponentStorage::get_storage<Animation>() {
    return animations_;
}

template<>
const std::unordered_map<Entity, Animation>& ComponentStorage::get_storage<Animation>() const {
    return animations_;
}

template<>
std::unordered_map<Entity, GridPosition>& ComponentStorage::get_storage<GridPosition>() {
    return grid_positions_;
}

template<>
const std::unordered_map<Entity, GridPosition>& ComponentStorage::get_storage<GridPosition>() const {
    return grid_positions_;
}

template<>
std::unordered_map<Entity, BlockType>& ComponentStorage::get_storage<BlockType>() {
    return block_types_;
}

template<>
const std::unordered_map<Entity, BlockType>& ComponentStorage::get_storage<BlockType>() const {
    return block_types_;
}

template<>
std::unordered_map<Entity, Matched>& ComponentStorage::get_storage<Matched>() {
    return matcheds_;
}

template<>
const std::unordered_map<Entity, Matched>& ComponentStorage::get_storage<Matched>() const {
    return matcheds_;
}

template<>
std::unordered_map<Entity, Falling>& ComponentStorage::get_storage<Falling>() {
    return fallings_;
}

template<>
const std::unordered_map<Entity, Falling>& ComponentStorage::get_storage<Falling>() const {
    return fallings_;
}

template<>
std::unordered_map<Entity, AnimationState>& ComponentStorage::get_storage<AnimationState>() {
    return animation_states_;
}

template<>
const std::unordered_map<Entity, AnimationState>& ComponentStorage::get_storage<AnimationState>() const {
    return animation_states_;
}

template<>
std::unordered_map<Entity, PotionIngredient>& ComponentStorage::get_storage<PotionIngredient>() {
    return potion_ingredients_;
}

template<>
const std::unordered_map<Entity, PotionIngredient>& ComponentStorage::get_storage<PotionIngredient>() const {
    return potion_ingredients_;
}

template<>
std::unordered_map<Entity, PotionRequest>& ComponentStorage::get_storage<PotionRequest>() {
    return potion_requests_;
}

template<>
const std::unordered_map<Entity, PotionRequest>& ComponentStorage::get_storage<PotionRequest>() const {
    return potion_requests_;
}

template<>
std::unordered_map<Entity, PotionCauldron>& ComponentStorage::get_storage<PotionCauldron>() {
    return potion_cauldrons_;
}

template<>
const std::unordered_map<Entity, PotionCauldron>& ComponentStorage::get_storage<PotionCauldron>() const {
    return potion_cauldrons_;
}

template<>
std::unordered_map<Entity, PotionDayState>& ComponentStorage::get_storage<PotionDayState>() {
    return potion_day_states_;
}

template<>
const std::unordered_map<Entity, PotionDayState>& ComponentStorage::get_storage<PotionDayState>() const {
    return potion_day_states_;
}

template<>
std::unordered_map<Entity, PotionActionButton>& ComponentStorage::get_storage<PotionActionButton>() {
    return potion_action_buttons_;
}

template<>
const std::unordered_map<Entity, PotionActionButton>& ComponentStorage::get_storage<PotionActionButton>() const {
    return potion_action_buttons_;
}

// Template method implementations

template<typename T>
void ComponentStorage::add_component(Entity entity, const T& component) {
    // Get the storage map for this component type
    auto& storage = get_storage<T>();
    
    // Insert or update the component
    // If the entity already has this component type, this replaces it
    storage[entity] = component;
}

template<typename T>
std::optional<std::reference_wrapper<T>> ComponentStorage::get_component(Entity entity) {
    // Get the storage map for this component type
    auto& storage = get_storage<T>();
    
    // Look up the entity in the storage map
    auto it = storage.find(entity);
    
    if (it != storage.end()) {
        // Component found - return a reference wrapper to it
        return std::ref(it->second);
    } else {
        // Component not found - return empty optional
        return std::nullopt;
    }
}

template<typename T>
std::optional<std::reference_wrapper<const T>> ComponentStorage::get_component(Entity entity) const {
    // Get the storage map for this component type
    const auto& storage = get_storage<T>();
    
    // Look up the entity in the storage map
    auto it = storage.find(entity);
    
    if (it != storage.end()) {
        // Component found - return a const reference wrapper to it
        return std::cref(it->second);
    } else {
        // Component not found - return empty optional
        return std::nullopt;
    }
}

template<typename T>
void ComponentStorage::remove_component(Entity entity) {
    // Get the storage map for this component type
    auto& storage = get_storage<T>();
    
    // Remove the entity from the storage map
    // If the entity doesn't have this component, erase() is a no-op
    storage.erase(entity);
}

template<typename T>
bool ComponentStorage::has_component(Entity entity) const {
    // Get the storage map for this component type
    const auto& storage = get_storage<T>();
    
    // Check if the entity exists in the storage map
    return storage.find(entity) != storage.end();
}

template<typename T>
std::vector<Entity> ComponentStorage::entities_with_component() const {
    // Get the storage map for this component type
    const auto& storage = get_storage<T>();
    
    // Collect all entity IDs from the storage map
    std::vector<Entity> entities;
    entities.reserve(storage.size());  // Pre-allocate for efficiency
    
    for (const auto& [entity, component] : storage) {
        entities.push_back(entity);
    }
    
    return entities;
}

// Explicit template instantiations for the three component types
// This ensures the template methods are compiled for Position, Size, and Color

template void ComponentStorage::add_component<Position>(Entity, const Position&);
template void ComponentStorage::add_component<Size>(Entity, const Size&);
template void ComponentStorage::add_component<Color>(Entity, const Color&);
template void ComponentStorage::add_component<RenderLayer>(Entity, const RenderLayer&);
template void ComponentStorage::add_component<Input>(Entity, const Input&);
template void ComponentStorage::add_component<Velocity>(Entity, const Velocity&);

template void ComponentStorage::add_component<Images>(Entity, const Images&);

template void ComponentStorage::add_component<Text>(Entity, const Text&);
template void ComponentStorage::add_component<ScreenPosition>(Entity, const ScreenPosition&);

template void ComponentStorage::add_component<Rotation>(Entity, const Rotation&);
template void ComponentStorage::add_component<Collider>(Entity, const Collider&);
template void ComponentStorage::add_component<CircleCollider>(Entity, const CircleCollider&);
template void ComponentStorage::add_component<OBBCollider>(Entity, const OBBCollider&);
template void ComponentStorage::add_component<Lifetime>(Entity, const Lifetime&);
template void ComponentStorage::add_component<WrapAround>(Entity, const WrapAround&);
template void ComponentStorage::add_component<DestroyRequest>(Entity, const DestroyRequest&);
template void ComponentStorage::add_component<CollidedWith>(Entity, const CollidedWith&);
template void ComponentStorage::add_component<Script>(Entity, const Script&);
template void ComponentStorage::add_component<SpriteSheet>(Entity, const SpriteSheet&);
template void ComponentStorage::add_component<Animation>(Entity, const Animation&);
template void ComponentStorage::add_component<GridPosition>(Entity, const GridPosition&);
template void ComponentStorage::add_component<BlockType>(Entity, const BlockType&);
template void ComponentStorage::add_component<Matched>(Entity, const Matched&);
template void ComponentStorage::add_component<Falling>(Entity, const Falling&);
template void ComponentStorage::add_component<AnimationState>(Entity, const AnimationState&);

template std::optional<std::reference_wrapper<Position>> ComponentStorage::get_component<Position>(Entity);
template std::optional<std::reference_wrapper<Size>> ComponentStorage::get_component<Size>(Entity);
template std::optional<std::reference_wrapper<Color>> ComponentStorage::get_component<Color>(Entity);
template std::optional<std::reference_wrapper<RenderLayer>> ComponentStorage::get_component<RenderLayer>(Entity);
template std::optional<std::reference_wrapper<Input>> ComponentStorage::get_component<Input>(Entity);
template std::optional<std::reference_wrapper<Velocity>> ComponentStorage::get_component<Velocity>(Entity);

template std::optional<std::reference_wrapper<Images>> ComponentStorage::get_component<Images>(Entity);

template std::optional<std::reference_wrapper<Text>> ComponentStorage::get_component<Text>(Entity);
template std::optional<std::reference_wrapper<ScreenPosition>> ComponentStorage::get_component<ScreenPosition>(Entity);

template std::optional<std::reference_wrapper<Rotation>> ComponentStorage::get_component<Rotation>(Entity);
template std::optional<std::reference_wrapper<Collider>> ComponentStorage::get_component<Collider>(Entity);
template std::optional<std::reference_wrapper<CircleCollider>> ComponentStorage::get_component<CircleCollider>(Entity);
template std::optional<std::reference_wrapper<OBBCollider>> ComponentStorage::get_component<OBBCollider>(Entity);
template std::optional<std::reference_wrapper<Lifetime>> ComponentStorage::get_component<Lifetime>(Entity);
template std::optional<std::reference_wrapper<WrapAround>> ComponentStorage::get_component<WrapAround>(Entity);
template std::optional<std::reference_wrapper<DestroyRequest>> ComponentStorage::get_component<DestroyRequest>(Entity);
template std::optional<std::reference_wrapper<CollidedWith>> ComponentStorage::get_component<CollidedWith>(Entity);
template std::optional<std::reference_wrapper<Script>> ComponentStorage::get_component<Script>(Entity);
template std::optional<std::reference_wrapper<SpriteSheet>> ComponentStorage::get_component<SpriteSheet>(Entity);
template std::optional<std::reference_wrapper<Animation>> ComponentStorage::get_component<Animation>(Entity);
template std::optional<std::reference_wrapper<GridPosition>> ComponentStorage::get_component<GridPosition>(Entity);
template std::optional<std::reference_wrapper<BlockType>> ComponentStorage::get_component<BlockType>(Entity);
template std::optional<std::reference_wrapper<Matched>> ComponentStorage::get_component<Matched>(Entity);
template std::optional<std::reference_wrapper<Falling>> ComponentStorage::get_component<Falling>(Entity);
template std::optional<std::reference_wrapper<AnimationState>> ComponentStorage::get_component<AnimationState>(Entity);

template std::optional<std::reference_wrapper<const Position>> ComponentStorage::get_component<Position>(Entity) const;
template std::optional<std::reference_wrapper<const Size>> ComponentStorage::get_component<Size>(Entity) const;
template std::optional<std::reference_wrapper<const Color>> ComponentStorage::get_component<Color>(Entity) const;
template std::optional<std::reference_wrapper<const RenderLayer>> ComponentStorage::get_component<RenderLayer>(Entity) const;
template std::optional<std::reference_wrapper<const Input>> ComponentStorage::get_component<Input>(Entity) const;
template std::optional<std::reference_wrapper<const Velocity>> ComponentStorage::get_component<Velocity>(Entity) const;

template std::optional<std::reference_wrapper<const Images>> ComponentStorage::get_component<Images>(Entity) const;

template std::optional<std::reference_wrapper<const Text>> ComponentStorage::get_component<Text>(Entity) const;
template std::optional<std::reference_wrapper<const ScreenPosition>> ComponentStorage::get_component<ScreenPosition>(Entity) const;

template std::optional<std::reference_wrapper<const Rotation>> ComponentStorage::get_component<Rotation>(Entity) const;
template std::optional<std::reference_wrapper<const Collider>> ComponentStorage::get_component<Collider>(Entity) const;
template std::optional<std::reference_wrapper<const CircleCollider>> ComponentStorage::get_component<CircleCollider>(Entity) const;
template std::optional<std::reference_wrapper<const OBBCollider>> ComponentStorage::get_component<OBBCollider>(Entity) const;
template std::optional<std::reference_wrapper<const Lifetime>> ComponentStorage::get_component<Lifetime>(Entity) const;
template std::optional<std::reference_wrapper<const WrapAround>> ComponentStorage::get_component<WrapAround>(Entity) const;
template std::optional<std::reference_wrapper<const DestroyRequest>> ComponentStorage::get_component<DestroyRequest>(Entity) const;
template std::optional<std::reference_wrapper<const CollidedWith>> ComponentStorage::get_component<CollidedWith>(Entity) const;
template std::optional<std::reference_wrapper<const Script>> ComponentStorage::get_component<Script>(Entity) const;
template std::optional<std::reference_wrapper<const SpriteSheet>> ComponentStorage::get_component<SpriteSheet>(Entity) const;
template std::optional<std::reference_wrapper<const Animation>> ComponentStorage::get_component<Animation>(Entity) const;
template std::optional<std::reference_wrapper<const GridPosition>> ComponentStorage::get_component<GridPosition>(Entity) const;
template std::optional<std::reference_wrapper<const BlockType>> ComponentStorage::get_component<BlockType>(Entity) const;
template std::optional<std::reference_wrapper<const Matched>> ComponentStorage::get_component<Matched>(Entity) const;
template std::optional<std::reference_wrapper<const Falling>> ComponentStorage::get_component<Falling>(Entity) const;
template std::optional<std::reference_wrapper<const AnimationState>> ComponentStorage::get_component<AnimationState>(Entity) const;

template void ComponentStorage::remove_component<Position>(Entity);
template void ComponentStorage::remove_component<Size>(Entity);
template void ComponentStorage::remove_component<Color>(Entity);
template void ComponentStorage::remove_component<Input>(Entity);
template void ComponentStorage::remove_component<Velocity>(Entity);

template void ComponentStorage::remove_component<Images>(Entity);

template void ComponentStorage::remove_component<Text>(Entity);
template void ComponentStorage::remove_component<ScreenPosition>(Entity);

template void ComponentStorage::remove_component<Rotation>(Entity);
template void ComponentStorage::remove_component<Collider>(Entity);
template void ComponentStorage::remove_component<CircleCollider>(Entity);
template void ComponentStorage::remove_component<OBBCollider>(Entity);
template void ComponentStorage::remove_component<Lifetime>(Entity);
template void ComponentStorage::remove_component<WrapAround>(Entity);
template void ComponentStorage::remove_component<DestroyRequest>(Entity);
template void ComponentStorage::remove_component<CollidedWith>(Entity);
template void ComponentStorage::remove_component<Script>(Entity);
template void ComponentStorage::remove_component<SpriteSheet>(Entity);
template void ComponentStorage::remove_component<Animation>(Entity);
template void ComponentStorage::remove_component<GridPosition>(Entity);
template void ComponentStorage::remove_component<BlockType>(Entity);
template void ComponentStorage::remove_component<Matched>(Entity);
template void ComponentStorage::remove_component<Falling>(Entity);
template void ComponentStorage::remove_component<AnimationState>(Entity);

template bool ComponentStorage::has_component<Position>(Entity) const;
template bool ComponentStorage::has_component<Size>(Entity) const;
template bool ComponentStorage::has_component<Color>(Entity) const;
template bool ComponentStorage::has_component<Input>(Entity) const;
template bool ComponentStorage::has_component<Velocity>(Entity) const;

template bool ComponentStorage::has_component<Images>(Entity) const;

template bool ComponentStorage::has_component<Text>(Entity) const;
template bool ComponentStorage::has_component<ScreenPosition>(Entity) const;

template bool ComponentStorage::has_component<Rotation>(Entity) const;
template bool ComponentStorage::has_component<Collider>(Entity) const;
template bool ComponentStorage::has_component<CircleCollider>(Entity) const;
template bool ComponentStorage::has_component<OBBCollider>(Entity) const;
template bool ComponentStorage::has_component<Lifetime>(Entity) const;
template bool ComponentStorage::has_component<WrapAround>(Entity) const;
template bool ComponentStorage::has_component<DestroyRequest>(Entity) const;
template bool ComponentStorage::has_component<CollidedWith>(Entity) const;
template bool ComponentStorage::has_component<Script>(Entity) const;
template bool ComponentStorage::has_component<SpriteSheet>(Entity) const;
template bool ComponentStorage::has_component<Animation>(Entity) const;
template bool ComponentStorage::has_component<GridPosition>(Entity) const;
template bool ComponentStorage::has_component<BlockType>(Entity) const;
template bool ComponentStorage::has_component<Matched>(Entity) const;
template bool ComponentStorage::has_component<Falling>(Entity) const;
template bool ComponentStorage::has_component<AnimationState>(Entity) const;

template std::vector<Entity> ComponentStorage::entities_with_component<Position>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Size>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Color>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Input>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Velocity>() const;

template std::vector<Entity> ComponentStorage::entities_with_component<Images>() const;

template std::vector<Entity> ComponentStorage::entities_with_component<Text>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<ScreenPosition>() const;

template std::vector<Entity> ComponentStorage::entities_with_component<Rotation>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Collider>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<CircleCollider>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<OBBCollider>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Lifetime>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<WrapAround>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<DestroyRequest>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<CollidedWith>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Script>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<SpriteSheet>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Animation>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<GridPosition>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<BlockType>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Matched>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<Falling>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<AnimationState>() const;
template void ComponentStorage::add_component<PotionIngredient>(Entity, const PotionIngredient&);
template void ComponentStorage::add_component<PotionRequest>(Entity, const PotionRequest&);
template void ComponentStorage::add_component<PotionCauldron>(Entity, const PotionCauldron&);
template void ComponentStorage::add_component<PotionDayState>(Entity, const PotionDayState&);
template void ComponentStorage::add_component<PotionActionButton>(Entity, const PotionActionButton&);

template std::optional<std::reference_wrapper<PotionIngredient>> ComponentStorage::get_component<PotionIngredient>(Entity);
template std::optional<std::reference_wrapper<PotionRequest>> ComponentStorage::get_component<PotionRequest>(Entity);
template std::optional<std::reference_wrapper<PotionCauldron>> ComponentStorage::get_component<PotionCauldron>(Entity);
template std::optional<std::reference_wrapper<PotionDayState>> ComponentStorage::get_component<PotionDayState>(Entity);
template std::optional<std::reference_wrapper<PotionActionButton>> ComponentStorage::get_component<PotionActionButton>(Entity);

template std::optional<std::reference_wrapper<const PotionIngredient>> ComponentStorage::get_component<PotionIngredient>(Entity) const;
template std::optional<std::reference_wrapper<const PotionRequest>> ComponentStorage::get_component<PotionRequest>(Entity) const;
template std::optional<std::reference_wrapper<const PotionCauldron>> ComponentStorage::get_component<PotionCauldron>(Entity) const;
template std::optional<std::reference_wrapper<const PotionDayState>> ComponentStorage::get_component<PotionDayState>(Entity) const;
template std::optional<std::reference_wrapper<const PotionActionButton>> ComponentStorage::get_component<PotionActionButton>(Entity) const;

template void ComponentStorage::remove_component<PotionIngredient>(Entity);
template void ComponentStorage::remove_component<PotionRequest>(Entity);
template void ComponentStorage::remove_component<PotionCauldron>(Entity);
template void ComponentStorage::remove_component<PotionDayState>(Entity);
template void ComponentStorage::remove_component<PotionActionButton>(Entity);

template bool ComponentStorage::has_component<PotionIngredient>(Entity) const;
template bool ComponentStorage::has_component<PotionRequest>(Entity) const;
template bool ComponentStorage::has_component<PotionCauldron>(Entity) const;
template bool ComponentStorage::has_component<PotionDayState>(Entity) const;
template bool ComponentStorage::has_component<PotionActionButton>(Entity) const;

template std::vector<Entity> ComponentStorage::entities_with_component<PotionIngredient>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<PotionRequest>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<PotionCauldron>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<PotionDayState>() const;
template std::vector<Entity> ComponentStorage::entities_with_component<PotionActionButton>() const;
