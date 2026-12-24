# Recipes

A **form group** is a text file listing game records. Recipes in the same form group share a cooking speed and are available at the same stations.

In xEdit, use the FormID under **Constructible Object (COBJ)**. For tomato soup, `0x0F4318~Skyrim.esm` is the recipe and `0x0F431C~Skyrim.esm` is the finished soup.

## Add a recipe from another mod

Find a similar recipe in `SKSE/Plugins/ImmersiveCooking/formGroups/` and add the new recipe to the same file. For a simple vegetable soup, use `SimpleVegetableSoups.txt`.

On a new line, type `0x` followed by the last six hex digits of the FormID (three for a light plugin), then `~` and the filename of the plugin that defines the recipe.

If you override the file in a mod manager, keep the original lines. Immersive Cooking reads only the active copy.

## Give one recipe its own time and stations

This example limits the tomato soup recipe above to the kettle and sets its cooking time to 10 in-game minutes.

Create `SKSE/Plugins/ImmersiveCooking/formGroups/MyTomatoSoup.txt` with this line.

```text
0x0F4318~Skyrim.esm
```

Open `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.

1. Add `MyTomatoSoup=6` under `[CookingSpeeds]`. Use the filename without `.txt` as the key.
2. Under `[Stations]`, find the kettle line starting with `0x12FE6~Skyrim.esm=`. If it's missing, copy the full line from `ImmersiveCooking.ini` in the same folder.
3. Append `,MyTomatoSoup` to that line. Keep the existing capacity and recipes.

To change which recipes a station offers, add or remove names in the comma-separated list after `|`. Immersive Cooking skips names that do not appear under `[CookingSpeeds]` in the same preset or an earlier one.
