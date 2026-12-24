# Recipes

## Add a recipe to an existing form group

To make a modded soup cook in the same pots and for the same length of time as tomato soup, add its recipe to `SKSE/Plugins/ImmersiveCooking/formGroups/SimpleVegetableSoups.txt`.

1. In xEdit, find the recipe under **Constructible Object (COBJ)**.
2. On a new line, enter `0x`, the recipe's FormID without its load order prefix, `~` and the filename of the plugin that defines it. Keep the last six hex digits for a regular plugin or the last three for a light plugin.

For example, the existing entry `0x0F4318~Skyrim.esm` identifies the tomato soup recipe. The finished soup has its own FormID, `0x0F431C~Skyrim.esm`.

A **form group** is a text file listing one record per line. If you supply your own copy of an existing file through a mod manager, keep the original lines too. Only the winning copy is read.

## Give one recipe its own time and stations

This example makes tomato soup available only in the kettle (`0x12FE6~Skyrim.esm`) and sets its cooking time to 10 in-game minutes. Other simple vegetable soups keep their settings.

Create `SKSE/Plugins/ImmersiveCooking/formGroups/MyTomatoSoup.txt` with this single line.

```text
0x0F4318~Skyrim.esm
```

Save the following in `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.

```ini
[CookingSpeeds]
MyTomatoSoup=6

[Stations]
0x12FE6~Skyrim.esm=3|ShellfishDishes,SimpleVegetableSoups,MixedVegetableSoups,CreamSoups,SeafoodChowders,SpecialtySoups,VegetableStews,SeafoodStews,MeatStews,HeartyMeatStews,CheeseWheels,Fondue,Confectionery,SimplePreparation,MyTomatoSoup
```

Immersive Cooking finds `MyTomatoSoup.txt` by its filename, creates the `MyTomatoSoup` workbench keyword and assigns it to the recipe. The later preset replaces the recipe's previous assignment.

To offer the recipe elsewhere, append `,MyTomatoSoup` to each additional station's full line. Names after `|` must already be defined under `[CookingSpeeds]` in the same preset or an earlier one. Unknown names are skipped.
