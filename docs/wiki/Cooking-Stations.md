# Cooking stations

## Add a fixed cooking station

To give a cooking station storage and the **Check food** prompt, add its furniture base record (FURN) to the appropriate file under `SKSE/Plugins/Containerize/formGroups/`.

| Station | File | Keyword covered by the default preset |
| --- | --- | --- |
| Cooking pot | `ImmersiveCookingPots.txt` | `CraftingCookpot` (`0xA5CB3~Skyrim.esm`) |
| Oven | `ImmersiveCookingOvens.txt` | `BYOHCraftingOven` (`0x0117F7~HearthFires.esm`) |

For example, the large cooking pot (`CraftingCookingPotLG`) already has this line in the pot file.

```text
0x104110~Skyrim.esm
```

Use the base FormID from the plugin that defines the furniture. A placed reference identifies only one instance in the world.

### Choose the recipes

If your station already has the corresponding keyword, it inherits that keyword's capacity and recipes. A station entry for the base record takes priority over keywords. If several keywords match, the first one on the base record wins.

For a station with no matching keyword, or to override the keyword's settings, add a line under `[Stations]` in `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`. This example gives the large cooking pot two slots and selects two soup groups.

```ini
[Stations]
0x104110~Skyrim.esm=2|SimpleVegetableSoups,MixedVegetableSoups
```

You can also use a Containerize form group as the station key. For example, `ImmersiveCookingCampfires` applies the same settings to every base record in `SKSE/Plugins/Containerize/formGroups/ImmersiveCookingCampfires.txt`.

## Add a portable pot

This example lets you cook with a glazed pot (`GlazedPot01`, `0xB9BD2~Skyrim.esm`). For a pot from another mod, use its **Misc. Item (MISC)** base record in both steps.

**Storage and recipes**

Append this line to `SKSE/Plugins/Containerize/formGroups/ImmersiveCookingPortables.txt`.

```text
0xB9BD2~Skyrim.esm
```

The shipped Containerize preset gives the pot storage. The `ImmersiveCookingPortables` entry under `[Stations]` gives it one slot and the default portable recipes.

**Heat detection**

Save this preset as `SKSE/Plugins/AlchemyOfTime/MISC/custom/GlazedPot.yml`.

```yaml
ownerLists:
- owners: 0xB9BD2~Skyrim.esm
  stages:
  - no: 0
    duration: .inf
  finalFormEditorID: 0xF~Skyrim.esm
  timeModulators:
  - FormEditorID: qAoTFireMain
    magnitude: 1
```

Restart Skyrim with **Portable Cooking** enabled. Drop the pot beside a fire listed in `SKSE/Plugins/AlchemyOfTime/formGroups/qAoTFireMain.txt`, release it and look at it. The **Cook** prompt appears when Alchemy of Time detects the fire.

This preset adds heat detection only. The bundled cookware effects use meshes fitted to specific pots.
