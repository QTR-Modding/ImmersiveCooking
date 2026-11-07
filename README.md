# Cooking Takes Time

Use a cooking pot's normal crafting menu. Supported food is placed in a Cooking Batch inside the pot until Alchemy of Time finishes its timer. Take a pending batch to cancel it and recover the consumed ingredient forms and quantities. Finished food appears directly in the pot's Containerize storage.

The first version supports cooked beef and tomato soup. Other recipes retain normal crafting. Each pot permits two active batches by default; configure supported furniture and its limits in the `[Stations]` section of `SKSE/Plugins/CookingTakesTime.ini`. A full pot cannot start another craft, but its storage remains available.

The `[Stations]` section accepts formgroup names, furniture or keyword EditorIDs, and plugin-qualified FormIDs. Later assignments to the same form replace earlier limits:

```ini
[Stations]
CookingTakesTimePots=2
0x68ADB~Skyrim.esm=4
```

Here, every pot in `CookingTakesTimePots` allows two pending batches, except furniture `0x68ADB~Skyrim.esm`, which allows four. A keyword entry applies to furniture carrying that keyword. Furniture entries take priority; otherwise the first matching keyword on the furniture supplies its limit. Each placed pot has its own limit. Furniture with no match keeps normal crafting. Added furniture also needs a matching Containerize storage preset.

The `[CookingTimes]` section maps food groups to cooking times in game hours, for example `Beef=0.06`. Set the matching numeric triggers in `SKSE/Plugins/AlchemyOfTime/MISC/custom/CookingTakesTime.yml` to the same times. Edit the matching text files under `SKSE/Plugins/CookingTakesTime/formGroups` to change the foods. Each line is an EditorID or plugin-qualified FormID. If a food appears in multiple groups, the first configured group supplies its time. Restart Skyrim after changing this configuration.

## Requirements

Skyrim SE 1.5.97 or AE 1.6.1170, SKSE, Containerize with token-mode/lifecycle support, Alchemy of Time with numeric keywords and its MISC module enabled. KID is not required.

Install the complete Data payload together with the matching native plugin. Start cooking through the vanilla recipe menu; use Containerize's storage action to collect finished food. With LoreBox, Dynamic Translation Framework and AoT's progress API, pending batches show food quantities, remaining time and progress. Pending storage cannot be opened. Burning and QuickLoot integration are outside this first version.

Cancellation refunds the ingredient forms and quantities actually removed during crafting. It does not restore their prior custom names, enchantments or AoT freshness. Progress and pending jobs are saved by AoT and Cooking Takes Time respectively.

## Build

This project uses `QTR-Modding/SKSE_template_QY`. Set `COMMONLIB_SSE_FOLDER` to the maintained CommonlibSE-MIT checkout and `VCPKG_ROOT` to vcpkg. API headers are installed through vcpkg.

Configure and build with the `release` CMake preset from a Visual Studio developer shell. The template's output helpers use your configured game and mod-folder environment variables.
