# Cooking stations

## Fixed stations

Find the station's **Furniture (FURN)** record in xEdit. Add its base FormID to the corresponding file under `SKSE/Plugins/Containerize/formGroups/` to enable storage and the **Check food** prompt.

| Station | File | Keyword covered by the default preset |
| --- | --- | --- |
| Cooking pot | `ImmersiveCookingPots.txt` | `CraftingCookpot` (`0xA5CB3~Skyrim.esm`) |
| Oven | `ImmersiveCookingOvens.txt` | `BYOHCraftingOven` (`0x0117F7~HearthFires.esm`) |

For example, the large cooking pot (`CraftingCookingPotLG`) appears in `ImmersiveCookingPots.txt` as `0x104110~Skyrim.esm`.

### Do I need a station entry?

1. **No matching keyword.** Add an entry to set the capacity and recipes.
2. **Matching keyword.** The first matching keyword on the furniture supplies both settings. Add an entry only to override them.

For example, this entry in `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini` gives the large cooking pot two slots and two soup groups.

```ini
[Stations]
0x104110~Skyrim.esm=2|SimpleVegetableSoups,MixedVegetableSoups
```

To configure several stations together, use a Containerize form group name in place of the FormID. For example, `ImmersiveCookingCampfires` applies to all records in `SKSE/Plugins/Containerize/formGroups/ImmersiveCookingCampfires.txt`.

## Portable pots

For a portable pot, use its **Misc. Item (MISC)** base FormID in both steps. This example uses a glazed pot (`GlazedPot01`, `0xB9BD2~Skyrim.esm`).

### 1. Set up storage and recipes

Append `0xB9BD2~Skyrim.esm` to `SKSE/Plugins/Containerize/formGroups/ImmersiveCookingPortables.txt`. The pot inherits one slot and the default portable recipes.

### 2. Enable heat detection

Save this as `SKSE/Plugins/AlchemyOfTime/MISC/custom/GlazedPot.yml`.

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

Restart Skyrim with **Portable Cooking** enabled. Drop the pot beside a fire listed in `SKSE/Plugins/AlchemyOfTime/formGroups/qAoTFireMain.txt`. Look at the pot for the **Cook** prompt.

This setup adds no visual effects. The bundled effects use meshes fitted to specific pots.
