# Cooking Takes Time

Use a cooking pot's normal crafting menu. Supported food is placed in a Cooking Batch inside the pot until Alchemy of Time finishes its timer. Take a pending batch to cancel it and recover the consumed ingredient forms and quantities. Finished food appears directly in the pot's Containerize storage.

The first version supports cooked beef and tomato soup. Other recipes retain normal crafting. Each pot permits two active batches by default; change `MaxJobsPerPot` in `SKSE/Plugins/CookingTakesTime.ini`. A full pot cannot start another craft, but its storage remains available.

The `[CookingTimes]` section maps food groups to cooking times in game hours, for example `Beef=0.06`. Set the matching numeric triggers in `SKSE/Plugins/AlchemyOfTime/MISC/custom/CookingTakesTime.yml` to the same times. Edit the matching text files under `SKSE/Plugins/CookingTakesTime/formGroups` to change the foods. Each line is an EditorID or plugin-qualified FormID. If a food appears in multiple groups, the first configured group supplies its time. Restart Skyrim after changing this configuration.

## Requirements

Skyrim SE 1.5.97 or AE 1.6.1170, SKSE, Containerize with token-mode/lifecycle support, Alchemy of Time with numeric keywords and its MISC module enabled. KID is not required.

Install the complete Data payload together with the matching native plugin. Start cooking through the vanilla recipe menu; use Containerize's storage action to collect finished food. With LoreBox, Dynamic Translation Framework and AoT's progress API, pending batches show food quantities, remaining time and progress. Pending storage cannot be opened. Burning and QuickLoot integration are outside this first version.

Cancellation refunds the ingredient forms and quantities actually removed during crafting. It does not restore their prior custom names, enchantments or AoT freshness. Progress and pending jobs are saved by AoT and Cooking Takes Time respectively.

## Build

This project starts from `QTR-Modding/SKSE_template_QY`. Set `COMMONLIB_SSE_FOLDER` to the merged QTR CommonLibVR-MIT checkout and `VCPKG_ROOT` to vcpkg. Keep the Containerize source checkout beside this repository, or set the CMake cache path `CONTAINERIZE_SOURCE`. Set `ALCHEMYOFTIME_SOURCE` to the Alchemy of Time checkout. Both public API headers are copied at configure time.

Configure and build with the `release` CMake preset. Override the binary directory with `-B` when using a separate build root. Compilation does not install files or launch Skyrim.
