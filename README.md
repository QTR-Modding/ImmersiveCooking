# Cooking Takes Time

Adds configurable delays to supported crafting recipes. Finished items go to the station's storage; retrieving an unfinished batch cancels it and refunds ingredients.

Requires Containerize, and Alchemy of Time.

## Configuration

`SKSE/Plugins/CookingTakesTime/presets/CookingTakesTime.ini` supplies the default station limits and crafting times (in-game hours). Defaults allow one batch per standalone pot, three for the two-pot spit rig, and four for ovens and campfires. Output form groups live in `SKSE/Plugins/CookingTakesTime/formGroups/`. Time values must match the triggers in Alchemy of Time's `CookingTakesTime.yml`.

Mods and compatibility patches can add their own INI in the same presets folder, named after the mod. Each file can contain `[Stations]`, `[CookingTimes]`, or both. Files load in filename order. Later station assignments replace earlier ones; food in multiple cooking-time groups keeps the first assigned time.
