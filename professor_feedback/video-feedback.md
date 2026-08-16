# Video Feedback — Aliya Salmanova

**Score: 10/10**

The demo video is excellent. Clear presentation of the Potion Witch game with well-explained mechanics and a solid walkthrough of the gameplay loop.

## Screenshot from Video

![Aliya's components.hpp showing singleton components](image.png)

The screenshot shows Aliya's `components.hpp` open in her IDE with game-specific singleton components (`PotionCauldron`, `PotionDayState`) that demonstrate good ECS architecture understanding. The comments correctly identify these as singleton components — components intended to have only one instance in the game world to hold global game state.

## Note on "Singleton" Usage

The term "singleton" in Aliya's code comments refers to the ECS pattern of a component that exists on exactly one entity (or is stored as a single global instance). This is a valid and common ECS pattern for game-wide state like cauldron selection or day progression. It is not the GoF Singleton anti-pattern — it's simply a single-instance component, which is the correct approach for shared game state in ECS.

## Debugging: Mouse Consumption

![Mouse consumption fix in potion_menu_system.cpp](MouseConsumption.png)

The discussion of the mouse consumption problem is an excellent demonstration of debugging in complex systems. The fix — consuming the click event at the end of the menu system update (`blackboard.set("mouse.clicked", false)`) so that only one menu state change happens per click and the event is never forwarded to gameplay — shows a clear understanding of how shared input state can cause unintended side effects when multiple systems read from the same source. This is a common and tricky class of bug in ECS architectures, and Aliya's solution is clean and well-commented.

## Note on Code in Repository

The code shown in the video (and visible in the screenshot) is **not** the same code present in the submitted repository. The repo contains the base engine `components.hpp` without Aliya's game-specific components (`PotionCauldron`, `PotionDayState`, `PotionRequest`, `PotionActionButton`, etc.). The final submission should include the complete, final version of all source code — not just the engine base.
