# Cooking times

To cut the cooking time for simple vegetable soups from 30 to 15 in-game minutes, add this to `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.

```ini
[CookingSpeeds]
SimpleVegetableSoups=4
```

`SKSE/Plugins/ImmersiveCooking/formGroups/SimpleVegetableSoups.txt` lists the [recipes](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes) affected by this change. With the default timer, cooking takes **60 ÷ speed** in-game minutes.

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

## Use a speed outside the table

For example, to cook poultry in 12 in-game minutes, use speed `5`.

1. In `SKSE/Plugins/AlchemyOfTime/MISC/custom/ImmersiveCooking.yml`, add `- FormEditorID: 5` under `timeModulators`. Match the indentation of the other speeds.
2. In `Z_MyCooking.ini`, add `PoultryCuts=5` under `[CookingSpeeds]`.
