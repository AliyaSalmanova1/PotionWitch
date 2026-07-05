# Design Document — Class-110 Final Project

**Student:** _your name_ Aliya Salmanova
**Date:** _the date you submit_ July 5, 2026
**Due:** Monday, July 6, 2026 (Deliverable 1)

Fill in every section below. Delete the italic prompts and replace them with your content. See `exercises.md` (Deliverable 1) for what each section should contain, and `LLM-Evaluation-Prompt.md` for how this document will be graded.

---

## 1. Game description

_Two to four paragraphs. Genre, theme, premise, audience. What does the player see when they start the game, and what do they do?_

This game is a small fantasy puzzle game about running a potion shop for fairies. The genre is a puzzle game with a cozy-dark witch theme. The player is a potion witch who must figure out how to brew the correct potions using limited ingredients.

When the game starts, the player sees a simplified potion shop screen. Fairies are shown on the left from top to bottom, and ingredient options are shown on the right with the available amount next to each ingredient. Each fairy has a potion name displayed next to them, showing what they need: love potion, sleep potion, truth potion, healing-soul potion, healing-health potion, delete memory potion, or poison potion. The player can press F5 to open the recipe list for the potions.

The puzzle is that there are multiple recipes for the same potion, but the ingredients are limited. The player has to choose recipe combinations that allow all fairies on the screen to receive the potions they need.

## 2. Core loop

_Three to five sentences. The single repeating activity at the heart of the game — what the player does, what feedback they get, and what makes them want to do it again. If you cannot state it in one sentence when pressed, the loop is not yet defined._

Each level shows several fairies with potion requests. There are three levels, representing three days, and each level has a greater number of fairies (by one), aka one more request. The player checks the recipe list, clicks ingredients to brew the needed potions, and tries to use the limited ingredients correctly. The game removes ingredients as they are used, and the player continues until you get to the end of the 3 days or until a potion becomes impossible to make. If you get to the end of the 3 days, the player wins. If you don't, you lose and have to start over again.

## 3. Controls and player goals

_How does the player interact? Keyboard, mouse, both? What are the win and loss conditions?_

The player uses the mouse to click ingredient buttons. The player can also press F5 to open or close the recipe list. The goal of each level is to satisfy every fairy request using the available ingredients. The player wins when all fairies receive correct potions. The player loses/must restart if they use ingredients in a way that makes some requests impossible to complete.

## 4. Starting class

_Which of Class-010 through Class-090 are you copying as your base, and why? One paragraph. See `narrative.md` for the per-class summary._

## 4. Starting class

I am copying Class-080 as my base because my game is a screen-based puzzle game with mouse interaction, sprites, text, and data-driven level content. I do not need player movement, enemy AI, or physics-heavy gameplay. I plan to reuse the rendering, input, entity/component structure, and JSON loading, then replace the existing puzzle rules with potion recipe logic.

## 5. Components

_List every component you plan to use. One line each: name — purpose — source. Mark each as **reused** (taken from the named class as-is), **modified** (taken and changed — say how), or **new** (written for this game)._

| Component | Purpose | Source | Status |
|-----------|---------|--------|--------|
| _ExampleComponent_ | _what it does_ | _Class-050_ | _reused / modified / new_ |
| _..._ | _..._ | _..._ | _..._ |


| Component | Purpose | Source | Status |
|-----------|---------|--------|--------|
| Transform | Positions fairies, buttons, ingredients, recipe text, and UI elements. | Class-080 | reused |
| Sprite | Displays fairy art, ingredient icons, and the potion shop background. | Class-080 | reused |
| TextLabel | Displays potion names, ingredient counts, recipe text, score text, and result messages. | Class-080 | modified |
| Clickable | Marks ingredient buttons and UI buttons as clickable. | Class-080 | modified |
| Fairy | Stores a fairy id, display name, sprite, and screen position. | New | new |
| PotionRequest | Stores which potion a fairy currently wants and whether that request has been completed. | New | new |
| IngredientStock | Stores each ingredient id, display name, icon, and remaining count. | New | new |
| Recipe | Stores which ingredient combinations create each potion. | New | new |
| SelectedIngredients | Stores the ingredients currently chosen for the potion being brewed. | New | new |
| RecipeBookState | Stores whether the recipe list is currently open or closed. | New | new |
| LevelState | Tracks the current day, win state, loss state, and number of completed potion requests. | New | new |
| ScoreState | Tracks how many potions were brewed correctly during the days. | New | new |

---

## 6. Systems

_Same format as components. List every system, one line each._

| System | Purpose | Source | Status |
|--------|---------|--------|--------|
| _ExampleSystem_ | _what it does_ | _Class-050_ | _reused / modified / new_ |
| _..._ | _..._ | _..._ | _..._ |


| System | Purpose | Source | Status |
|--------|---------|--------|--------|
| RenderSystem | Draws sprites, fairies, ingredients, buttons, and shop background. | Class-080 | reused |
| TextRenderSystem | Draws potion names, ingredient counts, recipe list text, result messages, and score text. | Class-080 | modified |
| InputSystem | Reads mouse clicks and the F5 key. | Class-080 | modified |
| ButtonClickSystem | Handles clicks on ingredient buttons, and Next Day button. | Class-080 | modified |
| LevelLoadSystem | Loads the current day’s fairies, ingredient counts, potion requests, and recipes from JSON. | Class-080 | modified |
| PotionRequestSystem | Assigns each fairy one of the fixed potion requests for the current level. The request list stays the same, but the fairy-to-request mapping can be shuffled. | New | new |
| RecipeBookSystem | Opens and closes the recipe list when the player presses F5. | New | new |
| IngredientSelectionSystem | Tracks which ingredients the player has clicked for the current potion. | New | new |
| RecipeValidationSystem | Checks whether the selected ingredients match a valid recipe for the needed potion. | New | new |
| InventorySystem | Decreases ingredient counts when ingredients are used. | New | new |
| LevelFlowSystem | Checks if the player has won the day, lost the day, or should move to the next day. | New | new |
| WinLoseSystem | Changes to win state if player gets to end of the 3 days and lose state if they can't or don't make a potion incorrectly. | New | new |


## 7. Data

_What lives in `GameData.json` (or your equivalent)? What gets tuned without recompiling? Be specific — give example field names and value types._

`GameData.json` will store the level content so I can tune the game without recompiling. It will include potion ids, fairy ids, ingredient ids, recipe combinations, ingredient counts, potion requests, and final score text. Each level will have a fixed list of potion requests, but those requests can be randomly assigned to different fairy sprites when the level starts.

Example fields include:

- `level_id`: number
- `day_name`: string
- `fairies`: array of fairy objects
- `fairy_id`: string
- `sprite`: string
- `request_potions`: array of required potion ids for the level
- `assigned_potion`: string
- `ingredient_counts`: object with ingredient ids and integer counts
- `recipes`: array of potion recipes
- `ingredients`: array of ingredient objects
- `win_text`: string
- `failure_text`: string

Example: a level might give the player two Rose Petals, one Honey, one Moonwater, and one Mirrorleaf. The fixed potion requests for that level are one Love Potion and one Truth Potion, but either request may be assigned to either fairy. The recipe list says that a Love Potion can be made with `Rose Petal + Honey` or `Rose Petal + Moonwater`, while a Truth Potion can only be made with `Mirrorleaf + Moonwater`. If the player uses `Rose Petal + Moonwater` for the Love Potion, they will not have Moonwater left for the Truth Potion and the level becomes impossible. The correct solution is to make the Love Potion with `Rose Petal + Honey`, saving `Mirrorleaf + Moonwater` for the Truth Potion.


## 8. Risks

_Two or three things you are not yet sure how to do, and your plan for each. Concrete unknowns and concrete plans only — generic risks ("I might run out of time") will be marked down._

1. **Risk:** _e.g. "I do not know how to do A\* pathfinding on a hex grid."_
   **Plan:** _e.g. "Spike it on Day 3 with a standalone test program before integrating into the game."_

2. **Risk:** _..._
   **Plan:** _..._

3. **Risk:** _..._  *(optional third risk)*
   **Plan:** _..._


1. **Risk:** The puzzle may become confusing if there are too many ingredients or requests.
   **Plan:** I will keep the first version small, with two fairies in the level, two ingredients for one recipe and one for the other, and only necessary visible ingredients.

2. **Risk:** Recipe checking may be tricky because multiple recipes can create the same potion.  
   **Plan:** I will write a small helper function that checks the selected ingredients against every valid recipe for the requested potion.

3. **Risk:** Randomly assigning fixed potion requests to different fairies could make the UI harder to track or debug.  
   **Plan:** I will keep the request list fixed for each level, then only shuffle which fairy sprite has which request. This keeps the level solvable while still making the fairies feel less repetitive.
