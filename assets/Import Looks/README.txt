Model Swap Framework Installer (Import Looks until 3.6.0)
========================================================

Brings Ratchet's looks from your own Ratchet & Clank 3 / Up Your Arsenal disc (and Ratchet: Deadlocked /
Ratchet: Gladiator disc, if you have one) into Model Swap Framework,
with the helmets of its Helmet option and the armors' colours. Windows, Linux, Steam Deck and macOS. Nothing from
another game ships with the mod: it reads your discs on your computer, and nothing is sent anywhere.

1. Start Going Commando with the mod on: while there are no imports yet, the installer opens on its own
   (Steam Deck: start it from Desktop Mode this first time, so its page can open). To run it again: turn on
   Run Model Swap Framework Installer (the first setting in the launcher's Mods tab), or open
   "Model Swap Framework Installer" at the top of the mod's folder (the mod puts it there at every start: an .exe on
   Windows, a .desktop or .sh on Linux and Steam Deck, an .app on macOS). It uses OpenRAC's own Python; if it can't
   find OpenRAC it asks for OpenRAC's folder once.
   Its pages open in your web browser: one question a page, Next and Back (the arrow keys, Enter and
   Backspace, a swipe, or a controller's A and B). The Ship Shack's music plays, made from your own Going Commando
   disc (the button at the top right turns it off). Nothing is imported until the last page. Closing the page
   before then changes nothing. Run it with --console for the old window.
2. It finds your other games itself (3.6.0): the copies of the discs OpenRAC keeps once you've set Up Your Arsenal
   or Deadlocked up in it come first, then disc images in the usual places (Downloads, Documents, Desktop, Games,
   ROMs, EmuDeck's roms, a drive's Games folder) and Tools of Destruction in RPCS3's own folder. The "Games to
   Import" page shows each as a path box, checked as you type (green: found; red: not that game), with
   Browse (3.9.1: a folder list in the page itself), and a box for your Slim's Customs packs folder. Leave a box empty to skip
   that game. It remembers what you choose.
3. It goes game by game. Up Your Arsenal: Y or N for its content, then tick its looks (All and None
   buttons; in --console, type numbers to untick or tick, A all, N none, Enter to go on), Armor Progression, the Cosmetics Stations (Modern or Classic:
   Modern is Up Your Arsenal's armor vendor pod in place of every Cosmetics Station; it needs your Up Your Arsenal
   disc image and OpenRAC's Up Your Arsenal, played once), then its ship paints. Deadlocked /
   Gladiator: Y or N, then tick its looks. Tools of Destruction: tick the paints the Aphelion is made in.
   Ratchet & Clank 2 Preview (8 Aug 2003): Y or N for its Ammo Crate and Ammo Drop. Then
   Wrench Cheat, Class numbers and Carbonox scaling (Y or N; each is explained), then tick the .zip and .rar packs it found in
   your folder (their armors are listed with their protection, price and vendor). A game it doesn't find is
   skipped, and noted at the end.
4. Restart the game (or start it): visit a Cosmetics Station beside a weapon vendor.
5. Android: OpenRAC for Android can't run this tool. On its last page, press "Make a copy for Android": it makes
   "Model Swap Framework <version> for Android.zip" (the mod's Android release, from your folder or Downloads, or
   downloaded from the mod's GitHub release, with your imports in it). Copy it to the phone, then in the launcher:
   Mods, Add a mod, File..., and choose it. Use the same Going Commando disc version on both.

Looks: Alpha Combat Suit, Magnaplate, Adamantine, Aegis Mark V, Infernox (armors), Old School Ratchet,
Buginoid, Brainius, Constructobot, Robo Rooster, Trooper, Robo (skins). From Deadlocked: Marauder, Avenger,
Crusader, Vindicator, Liberator, each with its Duo (co-op) colours and its full-head helmet, looks only. From
Up Your Arsenal's multiplayer (read from OpenRAC's own Up Your Arsenal, so it must be set up in OpenRAC and played
once, not from the disc): Thug, Blarg, Tyhrranoid, Ninja, Gladiola, Bruiser, Hotbot, Bones, Skrunch, Gray,
Dr. Nefarious, Beach Bunny, Constructobot (MP) and Dan Johnson, each with its own head, looks only, there
from the start. From Deadlocked's multiplayer (its disc's online file): Ace Hardlight, Alpha Clank, Battle Bot,
DreadBot, Eugene, Eviscerator, Jak, Kid Nova, King Claude, Landshark, Mr. Sunshine, Reaper, Shellshock, Squidzor,
Starshield, The Muscle, Thriller, Venus, Vernon and W3RM, each in the red and the blue team's colours, with its
own head, looks only, there from the start. A Slim's Customs pack's looks are made from the look each was painted on
(left out if that look isn't imported): a new look goes in the Cosmetics Stations' Custom tab, one in place of another
takes its place, and one sold as armor joins Armor Progression by its protection. The armors' colours (and the game's own four armors' colours) are made
from the discs' textures at their own size and quality. Each version's two main colours are worked out for the Cosmetics Stations' swatches. The stations' and the wrench menu's icons are made too (3.8.0): Up Your Arsenal's and Deadlocked's own armor icons from their discs, an outline of each other look's head and of the Carbonox, Infernox and Deadlocked helmets seen from the front, the Omniwrenches' heads and the lightsaber's handle. With everything ticked the imports take about 275 MB. Running the tool again replaces
the imports with what you tick.

Ratchet & Clank 2's preview disc (8 August 2003, an .iso in your folder): its rust-orange Ammo Crate and red Ammo
Drop replace the game's blue ones on every planet. They go in OpenRAC's texture pack folder for each version you
have (Planets/Prototype Ammo Crate and Planets/Prototype Ammo Drops); answering N takes them out again.

Ships (Browse Customs at the Ship Shack): the Aphelion, made from your Tools of Destruction (PS3) anywhere in your
folder: a decrypted disc image (.iso), the game's files (its PS3_GAME
folder), or the game as RPCS3 installed it (dev_hdd0/game/<its id>). An encrypted .iso or a PSN package (.pkg) can't be
read as it is: decrypt the .iso, or install the .pkg in RPCS3 (File > Install Packages) and put that game folder in
your folder. Import Looks tells you which it found. In its own colours and in every paint, the game's and your Slim's Customs ones, painted the way the game
paints the Star Explorer, with each paint's pictures (moons, flowers, dots, flames, streaks...) moved onto the same
place on the ship and all-over patterns copied across, drawn 1024 x 1024 in full colour from the paints at their full
size. In its cockpit, the game's floating TV screen frames the picture Fizzwidget calls from in the flights between
planets, where the Star Explorer's own screen frames it. Every one of the game's own paints, Up Your Arsenal's
sixteen and the thirteen of the Slim's Customs 18 - 30 pack are drawn anew for the Aphelion's own shape (layers/: this mod's own paint, laid over your Aphelion's own
pictures at 1024 x 1024, engines, wing joins and the nose's gap left as they are; each only on the picture it was
drawn for, known by the picture itself and never by its name, so your own paints keep their own pictures); its glyphs get a thin
black border, made from your own picture. Its yoke sits where the Star Explorer's does, so Ratchet's hands hold it.
It is made twice in each paint: as parked, and as flown with its wings open (moby_NNNN_open.glb, for the flights
and space combat). Parked, its wing plates are kept apart (moby_NNNN_bare.glb, the ship without them, and
moby_NNNN_wing1.glb and _wing2.glb, the plates on the Star Explorer's wing parts), so they can open at the take-off. Its TV has a housing behind it, so the picture can't be seen through its back from afar. Every colour of the game's own pictures is kept (each texel keeps its own colour, or its own light and shade
under a paint). About 25 MB, and about 1.9 MB more for each of your Slim's Customs paints. The ship takes a few minutes: Import Looks says
"Working, do not close this window..." while it makes it, and names each paint as it builds it.

Up Your Arsenal's ship paints: its 16 Star Explorer paints Going Commando doesn't sell, read from OpenRAC's own Up
Your Arsenal (its other paints are Going Commando's own: left out). Hooked On Onyx is Going Commando's own unused
paint: its picture comes from Going Commando's own, with Up Your Arsenal's skill points (8). Sold in Browse Customs, and on the Aphelion too.
About 3.5 MB each.

Up Your Arsenal's lightsaber (3.5.0): its double-edged lightsaber, read from OpenRAC's own Up Your Arsenal (its hilt;
the glowing blades are made from Up Your Arsenal's own numbers and colours), in Standard, Gold and Platinum, for the
ship's wrench menu once you have the Omniwrench 12000. Left out if OpenRAC's Up Your Arsenal isn't set up.

Showroom Star Explorer is part of Model Swap Framework now: while it is turned on in the launcher, Import Looks
won't run (turn it off in the Mods tab).
