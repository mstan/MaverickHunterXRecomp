> [!NOTE]
> A special thank you to Thomu for his generous support towards the project's development.

# Mega Man Maverick Hunter X Recompiled

Mega Man Maverick Hunter X (PSP) running as a native Windows and Linux
application, with widescreen, higher internal resolutions and controller
support. Built on [PSPLLR](https://github.com/mstan/pspllr), a PSP static
recompiler.

**[Download the latest release](https://github.com/mstan/MaverickHunterXRecomp/releases/latest)**

<p align="center">
  <img src="docs/images/mhx-widescreen.png" width="880" alt="Maverick Hunter X in widescreen">
</p>

> **Early preview.** The game is playable, it has been verified on a normal campaign.
> Please report problems in
> [Issues](https://github.com/mstan/MaverickHunterXRecomp/issues).

## Features

- **Instant Movement** skips the brief wait when you start walking left or
  right. It's on by default. Turn it off under **Mods** before pressing
  **Play** to use the original timing.
- **Widescreen**, on by default. Fit to screen follows your window size; fixed
  16:9, 21:9 and 32:9 views are also available. Turn it off for the original
  PSP picture.
- **Higher internal resolution** (2x, 3x or 4x) and **supersampling**. Both are
  on at 2x by default.
- Resizable window, keyboard and XInput controllers.
- Native PSP saves, kept separate from the application so updates don't touch
  them.
- Windows, and Linux (a self-contained `.run`, also started on Steam Deck).

<table>
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/mhx-native-1x.png" width="430" alt="Native PSP resolution">
      <br><b>Native resolution (1x)</b>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/mhx-internal-4x.png" width="430" alt="4x internal resolution">
      <br><b>4x internal resolution</b>
    </td>
  </tr>
</table>

<p align="center">
  <img src="docs/images/mhx-ultrawide-21x9.png" width="880" alt="Maverick Hunter X at 21:9">
  <br><b>21:9 ultrawide</b>
</p>

<p align="center">
  <img src="docs/images/mhx-launcher.png" width="560" alt="The launcher">
  <br><b>The launcher: pick your disc image, controls and mods</b>
</p>

## What you need

Your own copy of **Mega Man Maverick Hunter X, USA v1.01 (ULUS10068)**: a plain
ISO, or a CSO, ZSO, CHD or ZIP of it. Nothing else, and no PSP firmware. No game
data is included with this project. The plain ISO has

| | |
|---|---|
| Size | 470,515,712 bytes |
| SHA-256 | `da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27` |

A compressed image is uncompressed once, into the `UserData` folder, when you
press **Play**; that needs 0.5 GB there. Your image is only read, never changed.
Version 0.4.0 and older take a plain ISO only.

## Playing

1. Download and extract the release for your platform.
2. Open **MaverickHunterX** (`MaverickHunterX.exe` on Windows; on Linux, mark
   the `.run` executable and start it).
3. Select your disc image and press **Play**.

Options such as widescreen, internal resolution and controls are under
**Mods** and the settings pages in the launcher.

**Keyboard:** arrows = D-pad, X = Cross, A = Circle, Z = Square, S = Triangle,
Q / W = L / R, Enter = Start, Right Shift = Select.

Saves and settings live in the `UserData` folder next to the application.
Keep it when you update. The launcher remembers your disc image, so you only
pick it once.

Saves from a PSP or an emulator: **Import** beside "Save" takes a save folder (the
one with `PARAM.SFO`) or a folder with several. **Clear** and Import keep what they
replace in a dated folder. If an older version kept its saves in a Memory Stick
folder you chose, they are copied over once, on the first start.

## Building from source

Building is for developers; most players should use the release download.
You need Python 3.11+, Git, and MSYS2 with the MinGW x64 GCC, CMake, Ninja,
ccache and SDL2 packages.

```powershell
git clone --recurse-submodules https://github.com/mstan/MaverickHunterXRecomp.git
cd MaverickHunterXRecomp
./engine/build.ps1 -Title ./game.toml -Image D:/Games/MaverickHunterX.iso -Output ./build/app
```

The game code is generated from your ISO during the build; your ISO is never
modified. See the [PSPLLR](https://github.com/mstan/pspllr) repository for
engine details.

## Legal

This project contains no Capcom game data, and no Sony firmware. You must
supply your own legally obtained copy of the game. Mega Man and Maverick Hunter
X are trademarks of Capcom. This project is not affiliated with or endorsed by
Capcom or Sony.

Original files in this repository are licensed under the PolyForm
Noncommercial License 1.0.0, except the GPL-3.0 title hooks that compile into
the engine runtime. See [LICENSING.md](LICENSING.md).

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>

## Acknowledgments

Thank you, **doofytheyam**, for contributing the buster artwork we adapted for the Windows app icon.
