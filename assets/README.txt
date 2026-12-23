Model Swap Framework: what the mod writes here
===============================================

By the Model Swap Framework mod (rac2-model-swap-framework, by Slim Cognito) for OpenRAC.

Its Cosmetics Stations draw the looks the Import Looks tool
made from your own Ratchet & Clank 3 disc and OpenRAC's extracted Going Commando. The tool keeps them
once in imports/ inside the mod's folder. When the game starts, the mod puts into this folder, for every
level, assets/level_NN/:

  - classes.json, which adds the imports' classes (6009-6019 and 6034-7999: numbers the game doesn't
    use, and the ship paints' 8000-9999), naming each model where it is in imports/ (a level with a
    Cosmetics Station lists every look, the others only the look worn; every level lists the helmets,
    drawn as the game's own helmet piece; the looks made with the Carbonox and Infernox helmets, whose
    ear covers move, are listed only for the look worn, at every level);
  - textures/ship_paint_17.png, a hard link of showroom_silver.png (beside this file): Showroom Silver, the
    game's unused paint 17, which the Ship Shack sells;
  - a hard link (the same file on disk, no extra space; a copy where links can't be made) of the ship
    paint models that wear the game's own paint picture: OpenRAC swaps that picture only for a model in
    the level's folder. Imports made before MSF 2.4.0 have every file linked, until Import Looks runs again.

The flights between planets (level_95 to level_98) also name imports/mobys/flight.gltf: a few lines the mod
writes as the look you wear changes, naming that look's model and its helmet's (the flight_h files Import Looks
makes), so that a save loaded straight into a flight shows his helmet, which the game's flight has no piece for.

OpenRAC reads a mod's assets folder before the game's extracted files when a level loads. Nothing
outside the mod's folder is written: the game's extracted files and your saves are never changed, and
no file of the game is replaced or renamed.

To undo by hand: delete the assets/level_NN folders (imports must stay; the mod puts them back at the
next start). Removing the mod removes them all.
