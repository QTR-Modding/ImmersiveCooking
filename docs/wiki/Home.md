# Immersive Cooking

| I want to... | Guide |
| --- | --- |
| Make a dish cook faster or slower | [Cooking times](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Cooking-Times) |
| Change how many batches can cook at once | [Station capacity](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Station-Capacity) |
| Add a recipe from another mod or change where it can be cooked | [Recipes](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes) |
| Add a cooking station or portable pot | [Cooking stations](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Cooking-Stations) |

## Where to put your changes

Paths start in your mod's folder. The default preset is `SKSE/Plugins/ImmersiveCooking/presets/ImmersiveCooking.ini`. To keep your changes separate, create `Z_MyCooking.ini` in the same folder. Restart Skyrim after editing.

Immersive Cooking reads the presets in alphabetical order. Within each file it reads `[CookingSpeeds]` first, then `[Stations]`. A later entry for the same recipe or station replaces the earlier one. When changing a station, copy the whole line so you keep its recipe list.
