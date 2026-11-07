# Cooking Takes Time

Use a cooking pot's or Hearthfire oven's normal crafting menu. Supported food is placed in a Cooking Batch inside the station until Alchemy of Time finishes its timer. Take a pending batch to cancel it and recover the consumed ingredient forms and quantities. Finished food appears directly in the station's Containerize storage.

The bundled presets cover all 94 official cooking recipes in the supplied vanilla/DLC/Creation Club recipe inventory: 79 cooking-pot recipes and 15 oven recipes. They have 93 distinct outputs because two salmon recipes produce the same Salmon Steak. Missing optional Creation Club items are skipped. Mod-added recipes retain normal crafting until their outputs are added to a food group. Each station permits two active batches by default; configure supported furniture and its limits in the `[Stations]` section of `SKSE/Plugins/CookingTakesTime.ini`. A full station cannot start another craft, but its storage remains available.

The `[Stations]` section accepts formgroup names, furniture or keyword EditorIDs, and plugin-qualified FormIDs. Later assignments to the same form replace earlier limits:

```ini
[Stations]
CookingTakesTimePots=2
CookingTakesTimeOvens=2
0x68ADB~Skyrim.esm=4
```

Here, every pot in `CookingTakesTimePots` and every oven in `CookingTakesTimeOvens` allows two pending batches, except furniture `0x68ADB~Skyrim.esm`, which allows four. A keyword entry applies to furniture carrying that keyword. Furniture entries take priority; otherwise the first matching keyword on the furniture supplies its limit. Each placed station has its own limit. Furniture with no match keeps normal crafting. Added furniture also needs a matching Containerize storage preset.

The `[CookingTimes]` section maps food form groups to cooking times **in game hours**. The ten default groups (`Minutes005` through `Minutes180`) cover preparation and cooking durations of 5, 10, 15, 20, 30, 45, 60, 90, 120 and 180 in-game minutes. `Minutes030=0.5`, for example, means 30 in-game minutes. Each group's TXT file under `SKSE/Plugins/CookingTakesTime/formGroups` contains output EditorIDs or plugin-qualified FormIDs (not recipe IDs). The older `Beef` and `Soup` group files are retained for existing custom configurations but are not used by the new defaults. If a food appears in multiple configured groups, the first configured group supplies its time.

The matching numeric trigger durations in `SKSE/Plugins/AlchemyOfTime/MISC/custom/CookingTakesTime.yml` **must be changed alongside any INI time change**. Add cooking furniture base FormIDs to the appropriate `SKSE/Plugins/Containerize/formGroups/CookingTakesTimePots.txt` or `CookingTakesTimeOvens.txt` and their station limits to `[Stations]` if needed. Restart Skyrim after changing these files.

## Requirements

Skyrim SE 1.5.97 or AE 1.6.1170, SKSE, Containerize with token-mode/lifecycle support, Alchemy of Time with numeric keywords and its MISC module enabled. KID is not required.

Install the complete Data payload together with the matching native plugin. Start cooking through the vanilla recipe menu; use Containerize's storage action to collect finished food. With LoreBox, Dynamic Translation Framework and AoT's progress API, pending batches show food quantities, remaining time and progress. Pending storage cannot be opened. Burning and QuickLoot integration are outside this first version.

Cancellation refunds the ingredient forms and quantities actually removed during crafting. It does not restore their prior custom names, enchantments or AoT freshness. Progress and pending jobs are saved by AoT and Cooking Takes Time respectively.

## Build

This project uses `QTR-Modding/SKSE_template_QY`. Set `COMMONLIB_SSE_FOLDER` to the maintained CommonlibSE-MIT checkout and `VCPKG_ROOT` to vcpkg. API headers are installed through vcpkg.

Configure and build with the `release` CMake preset from a Visual Studio developer shell. The template's output helpers use your configured game and mod-folder environment variables.
