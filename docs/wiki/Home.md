# Immersive Cooking

| I want to... | Guide |
| --- | --- |
| Make a dish cook faster or slower | [Cooking times](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Cooking-Times) |
| Change how many batches can cook at once | [Station capacity](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Station-Capacity) |
| Add a recipe from another mod or change where it can be cooked | [Recipes](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes) |
| Add a cooking station or portable pot | [Cooking stations](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Cooking-Stations) |

## Where to put your changes

Create `Z_MyCooking.ini` beside `ImmersiveCooking.ini` in `SKSE/Plugins/ImmersiveCooking/presets/`. All paths start in your mod's folder.

Immersive Cooking reads presets alphabetically. Later entries replace earlier ones for the same recipe or station. Within each preset, `[CookingSpeeds]` is read before `[Stations]`.

Add each section heading once and keep one line per station. Restart Skyrim after editing.
