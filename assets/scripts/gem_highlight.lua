-- gem_highlight.lua
--
-- Gem Crush match-highlight controller, implemented in Lua.
--
-- Each gem is a small state machine with states defined per color in
-- GameData.json's animation_definitions:
--   idle    -> the original resting/static pose
--   drift   -> the slow unmatched rotation added for Exercise 2
--   matched -> the fast wiggle shown while the gem is part of a match group
--
-- This script only chooses the current state. The frame numbers, frame_count,
-- frame_duration, and looping settings still come from GameData.json through
-- AnimationStateSystem.

function on_update(self, dt)
    local gems = engine.entities_with("Animation")
    for _, id in ipairs(gems) do
        local matched = engine.has_component(id, "Matched")
        local state = engine.get_animation_state(id)
        if matched and state ~= "matched" then
            engine.set_animation_state(id, "matched")
        elseif (not matched) and state ~= "drift" then
            engine.set_animation_state(id, "drift")
        end
    end
end