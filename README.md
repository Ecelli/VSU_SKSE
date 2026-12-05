# VSU Framework — SKSE port

A native (C++ / SKSE) reimplementation of the Papyrus **VSU Framework** ("Various States of Undress"). 
It's a drop-in replacement of the original. With a single major improvement as it accepts editor ID now

Rules are read at data load and applied through the same state model as the original: every item
has a state per `(modID, item, sex)`, and changing an actor's clothing means equipping the item
defined for the requested state.

## License

This project is licensed under the GNU General Public License v3.0 (GPL-3.0).
See the [LICENSE](LICENSE) file for details.

Copyright (C) 2026 Ecelli


## Requirements

- Skyrim Special Edition, Anniversary Edition or Skyrim VR (a single DLL serves all three).
- SKSE64 with Address Library (SKSEVR and its Address Library on VR).
- The original `VSUFramework.esp`. This port does not ship it; keep it installed because other
  mods reference its `VSU_State1/2/3` keywords.

## Installation

1. Install SKSE64 and Address Library.
2. Copy `SKSE/Plugins/VSU_SKSE.dll` into `Data/SKSE/Plugins/`.
3. Keep `VSUFramework.esp` installed.
4. Place rule files in `Data/vsu/` (see below).

**Migrating from the Papyrus version:** do not leave both script versions installed. Use this
port's `VSUFramework.pex` in place of the original one, and remove the original MCM script
(`VSUFrameworkMCM.pex`) and its dependency (`HexUtil.pex`) unless another mod needs them.

## Rule files

- Location: `Data/vsu/`, non-recursive. Only files ending in `_VSU.ini` are read.
- Files are sorted by name; when the same item is defined twice, the later file wins.
- One rule per line, six `|`-separated fields:

```
modID|state1|state2|state3|male|female
```

Example:

```
VSU|0x000123~Skyrim.esm|0x000456~Skyrim.esm|NONE|1|1
```

- **Form references** (KID syntax): `0xLOCAL~Plugin.esp`, a full form ID (`0xXXXXXXXX`), or an
  editor ID. `NONE` or an empty field means "no item for this state".
- **male / female**: `1` enables the rule for that sex. A rule with both set to `1` applies to
  both; at least one must be `1`.
- `#` starts a comment line; blank lines are ignored. Any line ending and a UTF-8 BOM are fine.
- States are `1`–`3`. An item with no rule for the actor's sex counts as state `0` (unknown).
- Malformed lines are skipped and reported in the log; the rest of the file still loads.

## API

The script `VSUFramework.psc` provides the papyrus API, see the document for the provided functions and their use
NOTABLE FUNCTIONS
- `unequipUnknownItems` — unequip worn items with no known state.
- `unequipUnreplacedItems` — unequip worn items that have no replacement for the target state.
- `removeOldItems` — remove replaced items from the inventory and carry their enchantment,
  temper and display name over to the new item.
- `equipDelay` — accepted for compatibility with the original API; it is not used by this port.

## Behaviour notes

- The rule database is built at data load and is derived only from installed mods and rule
  files. It is not stored in saves, so loading a save cannot leave it stale.
- `RebuildDatabase()` is for editing rule files mid-session. There is no MCM button.
- Rebuilds are atomic: a failed rebuild keeps the previous database.
- Property transfer happens shortly after the equip, (internal 0.2s delay).
  If the game is saved or closed within that window, the transfer is skipped and the old item
  may remain in the inventory.
- The transfer path is shared with weapons, but only armour has been verified in game.

## Logging

The log is `Documents/My Games/Skyrim Special Edition/VSU_SKSE.log`. On data load it lists the
rule files found, and unresolved plugin/form references are logged as warnings. Normal play
logs one line per clothing change plus warnings on failure.

## Building

Windows only. Requirements: CMake ≥ 3.24, Visual Studio with the C++ workload, vcpkg (with
`VCPKG_ROOT` set), and Skyrim SE installed (its path is read from the registry).

The build targets SE, AE and VR in one DLL. Script/BSA packaging still uses the **SE** install
path because VR ships no Papyrus compiler; on a machine with only VR installed that step is
skipped (the DLL is still built).

```
git submodule update --init --recursive
cmake --preset vs-windows-vcpkg-release
cmake --build --preset Release
```

Use `vs-windows-vcpkg-test` / `Test` for a Debug build. If `SKYRIM_MODS_FOLDER` is set, the
build also copies its artifacts into `<SKYRIM_MODS_FOLDER>\VSU_SKSE - Full Release` (Release) or
`VSU_SKSE - Test` (Debug).

## Credits

- Original VSU Framework and its Papyrus implementation: 
- **SeaSparrow**. SKSE template
