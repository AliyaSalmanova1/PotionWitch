# Postmortem — Class-110 Final Project

**Student:** Aliya Salmanova
**Date:** August 17, 2026
**Due:** Monday, August 18, 2026 (Deliverable 3)

Potion Witch became a three-day resource-allocation puzzle. Each day presents two to four fairy requests, a small shared ingredient stock, and one or more valid two-ingredient recipes for each request. The player selects ingredients, brews, and must preserve enough stock to satisfy every remaining request. A successful day advances the player, while using a valid but strategically wrong recipe can make a later request impossible and produces the loss state.

---

## 1. What worked

1. **Separating input, rules, and presentation paid off.** `PotionInputSystem` only interprets clicks: it selects ingredients, highlights a request, or records a brew request. `PotionBrewingSystem` then resolves the selected pair, changes stock, and returns a domain result (`DayComplete`, `Win`, or `Lose`). Finally, `PotionUiSystem` turns the component state into labels, icons, counts, and highlights. This separation made the central rules testable without SDL or a window. It also prevented UI changes from accidentally changing the recipe rules.

2. **Data-driven day variations made the scope manageable.** The `potion_witch_ui` and `potion_witch_card_variations` sections of `GameData.json` contain ingredient stocks, potion cards, recipe alternatives, and layouts. The `load_day` lambda rebuilds the active requests from that data rather than hard-coding three separate game modes. That meant I could tune a recipe, rearrange a card, or make the third day harder without recompiling the game. The replay path also rotates through authored card variations, so the game can present more than one puzzle set while still using the same systems.

3. **The interaction feedback is direct enough to support the puzzle.** Selected ingredient cards change color, the cauldron displays the selected names and icons, ingredient counts update after a brew, and request cards can be highlighted before the player commits. The `PotionMenuSystem` also gives the title screen separate instructions and credits states, while the game has explicit day-complete, win, and loss overlays. These small states made the final game feel like a complete loop rather than a single puzzle screen.

---

## 2. What did not work

1. **I started with too much UI construction in `main.cpp`.** I initially created cards, labels, overlays, and their state transitions directly in the application setup and game loop. That made changing a screen expensive because every new element needed an entity, several components, visibility handling, and cleanup. I later moved the title, instructions, and credits interaction into `PotionMenuSystem`, which was a clear improvement, but the day-loading and end-screen presentation code is still concentrated in `main.cpp`. With another week I would make a dedicated `PotionScreenSystem` or view factory that owns the repeated show/hide/reset behavior.

2. **Recipe availability checks should have been designed as a stronger puzzle solver from the beginning.** The current `PotionBrewingSystem` correctly detects the important failure case: after a successful brew, it checks whether every unfinished request still has at least one recipe whose ingredients remain in stock. That is clear and sufficient for the authored two-ingredient puzzles, but it does not reason about conflicts between two different unfinished requests that both still appear individually possible. A more general implementation would simulate the remaining requests or use a small backtracking search before accepting a brew, then warn the player before a move creates a dead end.

3. **The final game could use more polish around discovery and accessibility.** The instructions explain the controls, and the status line explains individual actions, but the recipe cards carry a lot of small text on the later days. I would prototype the third-day layout earlier, use larger or more graphical recipe tokens, and add a concise confirmation effect when a potion is brewed. This would make the multiple recipe alternatives easier to scan without reducing the puzzle challenge.

---

## 3. What you cut

I cut the separate F5 recipe-book screen from the design document. Instead, every active fairy card shows the potion and its valid recipe alternatives directly in the play area. This was a deliberate simplification: players need the information while deciding which shared ingredients to spend, and a separate overlay added interaction and layout work without improving the core decision.

I also cut the planned random fairy-to-request shuffle. Rather than generate random assignments, the game uses authored card variations in `GameData.json` and advances to another variation after a completed replay. This keeps the combinations solvable and makes each puzzle easier to test and tune. It is a smaller form of replayability, but it avoids accidentally generating an unclear or unsolvable puzzle.

The design document listed a `ScoreState` and seven specific potion names. The final game focuses on completing all requests instead of accumulating a score, because preserving ingredients is the meaningful success metric. It also uses a smaller, curated set of potion names across its three card variations instead of requiring all seven names in one playthrough. These cuts protected time for the title, instructions, credits, per-day progression, and both end states.

---

## 4. Engine debt

The engine has a solid ECS base, but it lacks a first-class way to build and manage a screen of UI. A Potion Witch screen is represented by many entities whose visibility is controlled by adding or removing `Color` or `Images` and whose labels are cleared manually. This works with the existing renderer, but a `UiView`/`UiGroup` abstraction with visibility, activation, and cleanup would eliminate a great deal of bookkeeping and would make title, instructions, gameplay, and overlay transitions less error-prone.

Input handling is another area I would improve. The main loop converts the SDL mouse position to world coordinates before writing `mouse.x`, `mouse.y`, and `mouse.clicked` onto the blackboard, while the specialized systems then perform their own rectangular hit tests. I would make the engine expose a reusable pointer-input service that owns the screen-to-world transform, edge detection, and hit testing. That would remove duplicated assumptions about coordinates and let buttons use a consistent API.

Finally, JSON loading is capable but low-level for a game with structured content. `GameData.json` is useful for tuning, yet `main.cpp` contains many lookups and manual assignments to translate its nested UI and card data into components. A typed asset loader with validation and error messages at the field level would make malformed data easier to diagnose and reduce the amount of application-specific parsing code. I would also add reusable ECS test fixtures so game tests do not each need local helpers to create ingredients, requests, and controller entities.

---

## 5. Technical deep dive (optional but recommended)

`PotionBrewingSystem` is the core rules system. The cauldron component owns the selected ingredient entities and a `brew_requested` flag. When the input system sets that flag, `PotionBrewingSystem::update()` first finds the cauldron and immediately clears the flag so one button click cannot brew repeatedly. It then compares the unordered selected pair against every recipe option on every active, incomplete `PotionRequest`. The requests and ingredients are entities, so a recipe stores entity pairs rather than duplicating names or counts.

If no active request matches, the system leaves all stock unchanged and writes a status message. It also detects the more helpful special case where the player made a recipe for a request that was already completed. If it finds a match, it marks that request complete, decrements the two selected ingredient stocks, clears the cauldron selection, and checks every unfinished request for at least one currently available recipe. The system returns a `PotionBrewOutcome` instead of directly changing the menu or drawing an overlay. The main loop decides whether the outcome should show the next-day, win, or loss presentation.

An alternative would have been a large input handler that immediately checked recipes, changed labels, decremented inventory, and switched screens. I rejected that because it would tie gameplay rules to SDL input and make the loss condition hard to test. The final structure lets the unit and property tests construct a tiny component storage, call the brewing system, and verify its state transitions without launching the game. It also leaves room to replace the simple remaining-recipe check with a fuller solver later without changing the input or UI systems.
