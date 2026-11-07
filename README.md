# Cooking Takes Time

Adds configurable delays to supported crafting recipes. Finished items go to the station's storage; retrieving an unfinished batch cancels it and refunds ingredients.

Requires Containerize, and Alchemy of Time.

## Configuration

`SKSE/Plugins/CookingTakesTime.ini` sets station limits and crafting times (in-game hours). Defaults allow one batch per standalone pot, three for the two-pot spit rig, and four for ovens and campfires. Output form groups live in `SKSE/Plugins/CookingTakesTime/formGroups/`. Time values must match the triggers in Alchemy of Time's `CookingTakesTime.yml`.
