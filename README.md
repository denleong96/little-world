# Little World

Little World turns the M-VAVE FM-1 into a musical toy for toddlers. The keyboard is a map of an animated world: keys on the left wake friends on the left of the screen, and pairs of white keys bring characters such as an elephant, a cow, a duck, a frog and a small red truck to life. The scenes are a farm, a beach and a snowy hill.

It is made for free play rather than learning songs. There are no menus or words on the screen. A child can press any key, or a whole handful of keys, and the notes still fit together over the ongoing music.

![Little World screen showing an elephant, a cow, a frog, a duck and other friends on a farm](world/docs/img/screen.png)

## Installing

Download `Install-Little-World-3.0.html` from the [v3.0 release](https://github.com/denleong96/little-world/releases/tag/v3.0). This installer already contains the firmware. The separate `littleworld-3.0.fwsc` file is the firmware package for The Firmware Hub and other FM-1 installers.

Installing firmware replaces what is on the FM-1 and may erase saved data. Before starting, back up any sounds, projects or settings from the current firmware using that firmware's own backup tool. Little World does not load projects or samples from other firmware. Keep the FM-1 charged or well powered, and let an adult do the installation.

1. Switch on the FM-1 and connect it directly to a computer with a USB data cable.
2. Close other apps and browser tabs that use MIDI, such as another firmware installer or editor.
3. Open the downloaded HTML installer in Google Chrome or Microsoft Edge.
4. Press **Install**, allow MIDI access when the browser asks, and choose the FM-1 if prompted.
5. Read the backup warning and confirm. The screen may show **UPDATING** or go dark. Do not close the page, unplug the USB cable or switch off the FM-1 until the installer says it is done. This can take several minutes.

**From official V15:** follow the steps above with the FM-1 running M-VAVE's V15 firmware.

**From another custom firmware:** switch on the FM-1 normally and follow the same steps. There is no need to put it into update mode first. This works with custom firmware whose update entry the installer recognises. If the installer says the FM-1 is running M-VAVE's Open firmware, restore the official firmware first, then install Little World.

If the FM-1 is not found, check that the cable carries data and close other MIDI apps. If the computer lists the FM-1 under a different name, use **Is the FM-1 under another name?** in the installer to try that port.

## Returning to the official firmware or switching to another firmware

Little World includes an update loader, so you can leave it again.

- **Official firmware:** open the same Little World installer, connect the FM-1 and go to **Back to the stock firmware**. Download M-VAVE's FM-1 firmware from the link provided, choose the downloaded `.fwsc` file and press **Install the stock firmware**. You can also restore the official firmware from [The Firmware Hub](https://thefirmwarehub.com/#official) or use M-VAVE's M-UPGRADE from [M-VAVE's download page](https://www.m-vave.com/download). M-UPGRADE 3.11 may not recognise every custom firmware; if it does not, use the Little World installer.
- **Another custom firmware:** connect the FM-1 while it is running Little World and use the other firmware's installer or The Firmware Hub.

## Recovery

- If an update is interrupted, reconnect the USB cable and press **Install** again. The FM-1 stays in update mode until the update finishes.
- If the installer reports that the FM-1 is in M-VAVE's own update mode, finish that update with M-UPGRADE or restore the official firmware using **Back to the stock firmware**.
- If the FM-1 no longer starts, follow [The Firmware Hub's FM-1 rescue guide](https://thefirmwarehub.com/tools/rescue/) or the [felucca-bsp recovery tools](https://github.com/hugelton/felucca-bsp/tree/e2b245b032017b5978aca1dcdffe2be7933d0f48/tools).

## Repository and building

- `world/` contains the app: `world.c` (motion and drawing), `sound.h`, `paint.h` and `clips.h`.
- `recordings/` contains the original ElevenLabs audio. `tools/cut_clips.py` cuts it into `world/clips`, and `tools/make_clips.py` generates `world/clips.h`.
- `FM1_BASE` pins the version of fm1-base used by the build.
- Every push to `main` runs [.github/workflows/build.yml](.github/workflows/build.yml), which tests and builds the firmware and puts the result on the `installer` branch. For a stable download, use the release.

The firmware is built with `tools/build.py` from the pinned fm1-base checkout. See the workflow for the exact setup and commands.

## Credits

- Little World by Dennis Leong.
- Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments, both under MPL-2.0.
- Fonts: Barlow Semi Condensed by The Barlow Project Authors, under SIL Open Font License 1.1.
- Voices and sound effects generated with ElevenLabs, used with permission.
- M-VAVE and FM-1 are trademarks of their respective owners. Little World is unofficial firmware and is not affiliated with M-VAVE.

## Licence

Little World's source code is licensed under the **Mozilla Public License 2.0** ([LICENSE](LICENSE)). Third-party components and audio remain under their own terms; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The audio is not relicensed under MPL-2.0.

The firmware is provided without warranty. Install it at your own risk.
