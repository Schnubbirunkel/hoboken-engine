# Hoboken Engine

*[Deutsch](README.de.md)*

A native client for **Superhero League of Hoboken** (Legend Entertainment, 1994) on macOS, Windows and Linux. No DOSBox needed.

**No game data is included.** You need your own copy of the game.

<a href="https://recomplauncher.com/game/hoboken-engine"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

## How it works

The game has no script files: its logic is machine code inside `SLH.EXE`. The engine loads that file from your copy and runs it on a built-in 16-bit interpreter, while graphics, sound, input and files are handled by native code. It is not a source port, and no original code is distributed.

![Headquarters](docs/game.png)

## Download

The [release page](https://github.com/Schnubbirunkel/hoboken-engine/releases/latest) has all versions.

- **Mac** (Apple silicon and Intel): open the `.dmg` and drag the app into Applications. macOS blocks the first start: System Settings > Privacy & Security > "Open Anyway".
- **Windows**: run the `.exe`. If there is a warning, click "More info" and "Run anyway".
- **Linux and Steam Deck**: unpack the `.tar.gz` and start `hoboken-engine` in the folder. On the Deck add it as a non-Steam game with the "Gamepad" layout. There is also an `.AppImage`; Microsoft's scanner on VirusTotal reports it (`Wacatac.B!ml`), most likely a false alarm about the packaging: the same program in the `.tar.gz` is not reported.

From version 0.8.3 on, GitHub signs where each download comes from. To check that a file was built here from this source: `gh attestation verify <file> -R Schnubbirunkel/hoboken-engine`

Then choose the folder that contains `SLH.EXE`, or drop it on the window. `F11` or `Alt+Enter` toggles fullscreen, `F12` opens the settings. The game folder is never changed.

![Settings](docs/settings.png)

Settings: aspect ratio (4:3 as on original monitors, or pixel perfect with whole-number scaling), graphics filter, scanlines, music device, volumes, cloud saves and language (English, German, French, Spanish).

## Achievements

![Achievements](docs/achievements.png)

There are 20 achievements. `F12` > "Achievements" lists them with your progress. Load an older saved game and the ones it already contains are unlocked at once. Three leave no trace in a saved game and only count from version 0.9.0 on: the pizza box, talking to yourself and losing a fight. In [RecompLauncher](https://recomplauncher.com/game/hoboken-engine) they also count for your profile there.

## Updates

The app looks for a new version on GitHub at start and every six hours and shows it in the top right corner. `F12` > "Update" downloads it, verifies the checksum, replaces the app and restarts it. Version 0.3.1 cannot do this yet. RecompLauncher is detected (`RECOMPLAUNCHER=1`): the updater is off there, and settings and saved games stay in the data folder of the launcher. Picture, sound and language can be set on the game's page in the launcher. Other launchers that manage updates themselves turn it off with `--no-update` or the environment variable `HOBOKEN_NO_UPDATE=1`.

## German translation and language packs

A complete German translation is built in: `F12` > "Language" > German, then restart the game. It is stored encrypted in [lang/de.pack](lang/de.pack) with a key computed from `HOBOSTR.DAT` in your own copy. Without the game it can neither be read nor loaded.

Packs for other languages are text files such as `hoboken-fr.lang`; drop one on the window and restart the game. The format is described in [src/langpack.h](src/langpack.h), and [tools/seal.py](tools/seal.py) seals or opens a pack.

**Walking with the keyboard:** arrow keys, two together (e.g. up and right) = diagonal. The numeric keypad and Home, Page Up, End, Page Down work too.

## Help in the game

![Storage cabinet with the best gear button, and the details of an item under the mouse](docs/heroes.png)

Additions to the original, and one well-hidden feature of it:

- **Skip the intro:** with the button in the top right corner, with `Esc`, or with Start on a controller.
- **What cures a condition?** Rest the mouse on "Paranoid", "Glowing" or any other condition. A hint shows how the hero gets rid of it and how good the chances are. This works on the hero page, in the party summary and in the lunch room.
- **Best gear:** at the storage cabinet this button gives the selected hero the strongest weapons and the best armor from the cabinet. What they replace goes back into it.
- **Long lists:** the mouse wheel scrolls the list under the mouse.
- **What does an item do?** Rest the mouse on it for a moment and you see the same text as with "Look": on the hero page, at the storage cabinet, in shops and in the lunch room.
- **Hand gear on:** this works on the road, too, the original just hides it well. Choose "Hero" on the map, hold the item and drag it to the portrait of another hero. On a controller, hold A and drag with the stick.
- **Swap heroes faster:** in the lunch room "Add" works right after "Remove". In the original you have to click the portrait at the top first.

## Controller

![Controller](docs/controller.png)

Everything can be reassigned: `F12` (or Select) > "Controller". Every button gets its action there, and the sticks have a task (pointer, walk, off), speed, dead zone and response. Pressing a button finds its row, left/right changes it. The defaults:

| Input | Action |
|---|---|
| Left stick / right stick | pointer, fast / precise |
| A or R2 / Y or L2 | left click / right click (help) |
| X / B | Yes (Enter) / No (Esc) |
| Start | game system menu (save, restore); the game only opens it in rooms, on the map click "SYSTEM" |
| D-pad | walk, two directions together = diagonal |
| Hold L1 | slow pointer |
| R1 | fight one round automatically |
| Press left stick | type date and time, handy as a name for a saved game |
| Press right stick | fight automatically to the end |
| Select | engine settings |

During the intro, Start skips the whole opening.

Select and Start together always open the settings, even if no button is assigned to them any more.

## Roland MT-32

Choose *Music device: Roland MT-32* and the folder with your own MT-32 or CM-32L ROM files (control and PCM ROM). They are copyrighted and not included. Without them the game keeps using AdLib.

## Cloud saves

Players sign in with Google by entering a short code on their phone or computer. Saved games are stored in the folder "Hoboken Engine" in their own Google Drive (`drive.file`); the program sees only files it created itself. If two devices changed the same slot, both versions are kept. Requires `curl`, which is part of macOS, Windows 10+ and most Linux systems.

Publishers need their own free OAuth client:

1. In the [Google Cloud Console](https://console.cloud.google.com/) create a project and enable the **Google Drive API**.
2. Set up the OAuth consent screen (audience *External*) and add the scope `https://www.googleapis.com/auth/drive.file` (Google no longer accepts `drive.appdata` for sign-in with a code).
3. Create an OAuth client of type **TVs and Limited Input devices**.
4. On the *Branding* page enter home page, privacy policy and terms of service (here: this repository, [PRIVACY.md](PRIVACY.md), [TERMS.md](TERMS.md)), then publish the app (*In production*). In *Testing*, sign-ins expire after seven days.
5. For releases store the values as repository secrets `HOBOKEN_GOOGLE_ID` and `HOBOKEN_GOOGLE_SECRET`. To try it locally, put a file `google-client.ini` in the settings folder:

       client_id=...
       client_secret=...

Settings folder: `~/Library/Application Support/HobokenEngine` (macOS), `%APPDATA%\HobokenEngine` (Windows), `~/.local/share/HobokenEngine` (Linux).

## Status

Playable, but not yet played through to the end. Tested: intro, headquarters, hero selection, storage cabinet, map, a complete fight, party summary, mission list, saving and restoring, MT-32 music with real ROMs, and signing in to cloud saves with a real Google account. Not yet checked: shops, conversations and later missions in the German translation.

**Found a bug?** Please open an [issue](https://github.com/Schnubbirunkel/hoboken-engine/issues) and attach `hoboken.log`. It records what happened when something went wrong, and it is in the settings folder (listed under [Cloud saves](#cloud-saves)).

## Build

    cmake -S . -B build && cmake --build build --config Release

SDL3, ymfm and mt32emu are downloaded automatically. Licences: this project MIT, SDL3 zlib, ymfm BSD-3-Clause, mt32emu (Munt) LGPL 2.1 or later.

Not affiliated with the rights holders of the game.

[Privacy](PRIVACY.md) · [Terms of use](TERMS.md)
