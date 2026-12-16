# WeaponSpawnerByVynnn

A lightweight, monochrome in-game weapon spawner `.asi` plugin for **Grand Theft Auto: San Andreas (v1.0 US)** built with **PluginSDK**, featuring full support for **Fastman92 Limit Adjuster (FLA)** add-on weapon IDs (`21000`–`22000`) and quick weapon removal tools.

Created by **Vynnn** with AI assistance.

---

## Features

- **Minimalist Monochrome UI**: Clean dark panel with crisp borders, auto-fitting text, and pagination (`8` items per page).
- **Categorized Original Weapons (44 Vanilla Weapons)**: Sorted alphabetically (`A–Z`) across 10 category filters (*Melee, Handguns, Shotguns, SMGs, Assault Rifles, Rifles, Heavy Weapons, Throwables, Special / Gear, All Weapons*).
- **Fastman92 Limit Adjuster (FLA) Support**: Automatically scans valid add-on weapon models in ID range **`21000` – `22000`**.
- **Manual ID Spawn**: Spawn any weapon directly by entering its **Weapon Type ID** (`1`–`46`) or **Model ID** (e.g. `356` or `21000`) with live name preview.
- **Custom Ammo Input**: Set custom ammo counts from `1` up to `99999` (melee and non-ammo gear automatically equip as 1 unit).
- **Quick Weapon Removal**:
  - **Remove Held Weapon**: Removes only the weapon currently held in CJ's hand and switches to unarmed.
  - **Remove All Weapons**: Clears all weapons from CJ's inventory/bag at once.

---

## Controls

| Key | Action |
| :--- | :--- |
| **`Ctrl + 6`** (or `Ctrl + Numpad 6`) | Open / Close Weapon Spawner menu |
| **`Up` / `Down`** | Navigate options / weapon list |
| **`Left` / `Right`** | Previous / Next page in weapon list |
| **`Enter`** | Select category / confirm weapon or ammo / execute action |
| **`Backspace`** | Delete digit / go back / close menu |
| **`0 – 9`** (or `Numpad 0 – 9`) | Enter Weapon/Model ID or Ammo amount |

---

## Installation

1. Ensure you have **GTA San Andreas v1.0 US** with an **ASI Loader** (e.g., *Ultimate ASI Loader* or *Silent's ASI Loader*) installed.
2. Download **`WeaponSpawnerByVynnn.asi`** from the [Releases](https://github.com/Vynnn1001/WeaponSpawnerByVynnn/releases) page.
3. Copy **`WeaponSpawnerByVynnn.asi`** into your GTA San Andreas root directory (the same folder as `gta_sa.exe`).
4. Launch the game and press **`Ctrl + 6`** during gameplay.

---

## Building from Source

1. Place this project inside `C:\DevTools\ASI-Compiler\Projects\WeaponSpawnerByVynnn\`.
2. Ensure **MSVC x86 (`devcmd.bat`)** and **PluginSDK** are located under `C:\DevTools\ASI-Compiler\Tools\`.
3. Run `build.bat` (or `build.bat rebuild` to compile PluginSDK from scratch).
4. The compiled **`WeaponSpawnerByVynnn.asi`** will be generated in the project folder.
