# Station capacity

The number before `|` is the number of batches a station can cook at once. **0 means unlimited.** A slot opens when a batch finishes or you cancel it.

## Give the kettle four slots

1. Open `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.
2. Under `[Stations]`, find the line starting with `0x12FE6~Skyrim.esm=`. If it's missing, copy the full kettle line from `ImmersiveCooking.ini` in the same folder.
3. Change `=3|` to `=4|`. Leave the [recipe list](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes) after `|` intact.
