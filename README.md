# Model Swap Framework

IMPORTANT - PLEASE READ

NOT COMPATIBLE WITH WRENCH SWAP - WRENCH SWAP 2.0 IS INCLUDED IN THIS MOD

THIS MOD RUNS A .BAT CALLED 'IMPORT LOOKS' UPON YOUR FIRST LAUNCH OF RATCHET AND CLANK 2 AFTER INSTALL. 
THIS IS SAFE AND VERIFIED AND IS REQUIRED FOR ANY ALTERNATIVE LOOKS AND UYA SKINS TO BE ADDED.
THE MOD IS SAFE TO USE WITHOUT THIS TOOL BUT THE SKINS WILL NOT BE ADDED. 
(WRENCH SWAP 2.0 AND COSMETICS STATIONS WILL STILL WORK BUT WITH MORE LIMITED FUNCTIONALITY.)

WHEN FIRST LAUNCHING THE GAME AFTER INSTALL,
FOLLOW THESE INSTRUCTIONS:
- Locate and select your Ratchet and Clank: Up Your Arsenal .iso in the prompt window
- Deselect any looks options you do not want added. All are selected by default and armors are tagged.
- Press Enter to move to the next step. (If you want all the armors and looks, you can press Enter as soon as you see the list of looks.)
- Read the next options carefully and use y for yes or n for no, then Enter
- When the Import Looks tool has completed it will tell you to press Enter to close the tool and then to restart your game
- Once this is done and you restart your game, please make note of any issues you might have and
let me know by posting as much information as you can, along with your OpenRAC log for that session,
at https://discord.com/channels/1552943308412686476/1574939175029838096


Import the Armors and cheats menu skins from Up Your Arsenal into Going Commando, Armors added to the 
Armor Vendors throughout the game with their UYA descriptions, with armor ratings and prices to match
the game's balancing instead of being straight copies of the GC armors!
Swap between looks you own at Cosmetics Stations, where you can find alternate looks for all your armors
and wear any armor equal to or weaker than your own with any protection level and any helmet!
Swap your wrench at your ship (This mod makes Wrench Swap obsolete and is more stable)
Buy armor from the Maktar Resort and Joba arena menus!

## In the game

### Cosmetics Stations

Brand new Megacorp vendors on almost every planet allow you to choose between looks for your armors!
Choose a Look, then Protection, then Helmet, then exit! Choices are persistent across your save file
and can be safely changed any time. Removing the mod is safe too!

### Wrench Swap 2.0

Once the ship is repaired on Tabora (or right from the start with Wrench Cheat), square lists the 
Omniwrenches you have found (8000, 10000, 12000) and lets you choose their Look and Damage separately!
All wrenches are owned by default during Challenge Mode, or if Wrench Cheat is selected.

## Armor Progression

UYA armors given damage resistance and added to the armor vendors! Chosen in Import Looks:

**Standard Progression**: the base game's armors as they are (protection, price, vendor), the UYA armors
mixed in!

| Armor | Damage blocked | Price | On sale from |
|---|---|---|---|
| Alpha Combat Suit | 15% | 20,000 | Maktar |
| Tetrafiber | 33% | 25,000 | Dobbo |
| Magnaplate | 40% | 40,000 | Dobbo |
| Adamantine | 48% | 80,000 | Joba |
| Duraplate | 56% | 100,000 | Boldan's armor vendor |
| Electrosteel | 70% | 250,000 | Snivelak's armor vendor |
| Aegis Mark V | 75% | 300,000 | Snivelak's armor vendor |
| Infernox | 80% | 500,000 | Grelbin's armor vendor |
| Carbonox | 90% | 1,000,000 | Grelbin's armor vendor |

**Rebalanced Progression**: the base game's armors rebalanced too, all armors distributed across three
playthroughs!

| Armor | Damage blocked | Price | On sale from |
|---|---|---|---|
| Alpha Combat Suit | 10% | 15,000 | Maktar |
| Tetrafiber | 20% | 30,000 | Dobbo |
| Magnaplate | 30% | 55,000 | Joba |
| Duraplate | 40% | 80,000 | Boldan's armor vendor |
| Adamantine | 50% | 150,000 | Snivelak's armor vendor |
| Electrosteel | 60% | 300,000 | Maktar, challenge mode 1 |
| Aegis Mark V | 70% | 500,000 | Joba, challenge mode 1 |
| Infernox | 85% | 1,000,000 | Boldan, challenge mode 2 |
| Carbonox | 95%, and 3% of hits do nothing | 5,000,000 | Grelbin's armor vendor, challenge mode 2 |

An armor goes on sale at every armor vendor when you first reach its planet (or that planet's armor
vendor), in that playthrough or a later one, and stays until you own it or better. 
A save catches up with the planets already on its map. An armor you haven't imported is left out. 
Buying an armor also gives you every armor below it that you don't own yet, with their protection and looks!

## Import Looks

The Looks, helmets and colours are made on your computer from your own discs: nothing from another game
is in this repository or its releases. 
Import Looks opens on its own when the game starts with the mod and no imports yet (Windows, Linux and 
Steam Deck; on Steam Deck, play from Desktop Mode the first time); once it's done, restart the game. It can 
also be run any time from the mod's `assets/Import Looks` folder (`Import Looks.bat` on Windows, 
`Import Looks.sh` on Linux and Steam Deck). It uses OpenRAC's own Python, asks for your Ratchet & Clank 3 / Up Your Arsenal 
disc image (NTSC or PAL) the first time, lets you tick the looks you want, and writes them into the mod's 
`imports/` folder: Alpha Combat Suit, Magnaplate, Adamantine, Aegis Mark V, Infernox, 
Old School Ratchet, Buginoid, Brainius, Constructobot, Robo Rooster, Trooper and Robo.

Import Looks asks three questions:

- **Armor Progression:** Standard or Rebalanced Progression, both shown (with the armors you ticked),
  and how buying one gives you those below it.

- **Wrench Cheat:** the choice to have all three Omniwrenches from the start, swappable at your ship,
instead of waiting until you find them normally.

- **Class numbers** (for modders): Each cosmetic's class number beside its name in game.
* Every look with every helmet and colour is a model of its own (classes 6009-6019, 6034-7999, numbers the
game doesn't use), so no file of the game's is replaced. When the game starts, the mod hard-links them
into its own `assets/level_NN/` folders and writes each level's `classes.json`; `assets/README.txt` says
what is there. Nothing outside the mod's folder is written.
