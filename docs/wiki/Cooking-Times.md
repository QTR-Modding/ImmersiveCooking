# Cooking times

To cut the cooking time for simple vegetable soups from 30 to 15 in-game minutes, save this in `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.

```ini
[CookingSpeeds]
SimpleVegetableSoups=4
```

`SKSE/Plugins/ImmersiveCooking/formGroups/SimpleVegetableSoups.txt` lists the [recipes](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes) affected by this change. The number is a speed multiplier. With the default one-hour timer, divide 60 by the speed to get the number of in-game minutes.

| Speed | In-game time |
| --- | --- |
| 12 | 5 minutes |
| 6 | 10 minutes |
| 4 | 15 minutes |
| 3 | 20 minutes |
| 2 | 30 minutes |
| 1.33 | About 45 minutes |
| 1 | 1 hour |
| 0.67 | About 1 hour 30 minutes |
| 0.5 | 2 hours |
| 0.33 | About 3 hours |

## Add a speed

The table lists the speeds included with Immersive Cooking. For a 12-minute cooking time, register speed `5` in `SKSE/Plugins/AlchemyOfTime/MISC/custom/ImmersiveCooking.yml` first.

1. Copy the line `- FormEditorID: 4` under `timeModulators`. Change the copy to `- FormEditorID: 5`, keeping the indentation.
2. Set `SimpleVegetableSoups=5` under `[CookingSpeeds]`.

Alchemy of Time creates a keyword for each speed. If that keyword is missing, Immersive Cooking cannot load the preset.
