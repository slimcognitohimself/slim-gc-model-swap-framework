Model Swap Framework: what the mod writes here
===============================================

By the Model Swap Framework mod (rac2-model-swap-framework, by Slim Cognito) for OpenRAC.

Its Cosmetics Stations draw the looks the Import Looks tool
made from your own Ratchet & Clank 3 disc and OpenRAC's extracted Going Commando. The tool keeps them
once in imports/ inside the mod's folder. When the game starts, the mod puts into this folder, for every
level, assets/level_NN/:

  - a hard link (the same file on disk, no extra space) of each file imports/catalogue.txt lists;
  - classes.json, which adds the imports' classes (6009-6019 and 6034-7999: numbers the game doesn't
    use) drawn with those files.

OpenRAC reads a mod's assets folder before the game's extracted files when a level loads. Nothing
outside the mod's folder is written: the game's extracted files and your saves are never changed, and
no file of the game is replaced or renamed.

To undo by hand: delete the assets/level_NN folders (imports must stay; the mod puts them back at the
next start). Removing the mod removes them all.
