# Design Document — Class-110 Final Project

**Student:** _your name_
**Date:** _the date you submit_
**Due:** Monday, July 6, 2026 (Deliverable 1)

Fill in every section below. Delete the italic prompts and replace them with your content. See `exercises.md` (Deliverable 1) for what each section should contain, and `LLM-Evaluation-Prompt.md` for how this document will be graded.

---

## 1. Game description

_Two to four paragraphs. Genre, theme, premise, audience. What does the player see when they start the game, and what do they do?_

---

## 2. Core loop

_Three to five sentences. The single repeating activity at the heart of the game — what the player does, what feedback they get, and what makes them want to do it again. If you cannot state it in one sentence when pressed, the loop is not yet defined._

---

## 3. Controls and player goals

_How does the player interact? Keyboard, mouse, both? What are the win and loss conditions?_

---

## 4. Starting class

_Which of Class-010 through Class-090 are you copying as your base, and why? One paragraph. See `narrative.md` for the per-class summary._

---

## 5. Components

_List every component you plan to use. One line each: name — purpose — source. Mark each as **reused** (taken from the named class as-is), **modified** (taken and changed — say how), or **new** (written for this game)._

| Component | Purpose | Source | Status |
|-----------|---------|--------|--------|
| _ExampleComponent_ | _what it does_ | _Class-050_ | _reused / modified / new_ |
| _..._ | _..._ | _..._ | _..._ |

---

## 6. Systems

_Same format as components. List every system, one line each._

| System | Purpose | Source | Status |
|--------|---------|--------|--------|
| _ExampleSystem_ | _what it does_ | _Class-050_ | _reused / modified / new_ |
| _..._ | _..._ | _..._ | _..._ |

---

## 7. Data

_What lives in `GameData.json` (or your equivalent)? What gets tuned without recompiling? Be specific — give example field names and value types._

---

## 8. Risks

_Two or three things you are not yet sure how to do, and your plan for each. Concrete unknowns and concrete plans only — generic risks ("I might run out of time") will be marked down._

1. **Risk:** _e.g. "I do not know how to do A\* pathfinding on a hex grid."_
   **Plan:** _e.g. "Spike it on Day 3 with a standalone test program before integrating into the game."_

2. **Risk:** _..._
   **Plan:** _..._

3. **Risk:** _..._  *(optional third risk)*
   **Plan:** _..._
