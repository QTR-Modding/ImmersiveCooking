# Station capacity

To give the kettle (`0x12FE6~Skyrim.esm`) four slots instead of three, save this in `SKSE/Plugins/ImmersiveCooking/presets/Z_MyCooking.ini`.

```ini
[Stations]
0x12FE6~Skyrim.esm=4|ShellfishDishes,SimpleVegetableSoups,MixedVegetableSoups,CreamSoups,SeafoodChowders,SpecialtySoups,VegetableStews,SeafoodStews,MeatStews,HeartyMeatStews,CheeseWheels,Fondue,Confectionery,SimplePreparation
```

The number before `|` is the maximum number of batches the station can hold. **0 means unlimited.** Each batch occupies one slot until it finishes or you cancel it. Finished food can stay in the station without using a slot.

For another station, copy its entire line from `ImmersiveCooking.ini` in the same folder. Change only the number before `|`. The names after it determine [which recipes are available](https://github.com/QTR-Modding/ImmersiveCooking/wiki/Recipes).
