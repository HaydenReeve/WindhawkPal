# Replace Start with Command Palette

[![Release](https://img.shields.io/github/v/release/HaydenReeve/WindhawkPal?label=release)](https://github.com/HaydenReeve/WindhawkPal/releases/latest) [![Unit tests](https://github.com/HaydenReeve/WindhawkPal/actions/workflows/tests.yml/badge.svg)](https://github.com/HaydenReeve/WindhawkPal/actions/workflows/tests.yml) [![Licence](https://img.shields.io/github/license/HaydenReeve/WindhawkPal?label=licence)](LICENSE)

Tap the Win key and PowerToys Command Palette opens in place of Start.

![Tap Win, then type calc, and Command Palette opens with calc already in its search box](assets/readme/hero.svg)

Start's search runs on Windows Search, which is slow. Most of the menu is pins and recommendations. Command Palette opens fast, ranks apps well, and with extensions such as Everything, file search becomes useful again.

![A Win tap opens Command Palette, Win+E runs as usual, a Win tap while a push-to-talk key is held still opens the palette, and a second tap closes it](assets/readme/win-press.svg)

Your Win+key shortcuts keep working. Keys you type straight after the tap go into the palette's search box, even before the palette has finished appearing.

A key you already hold when you press Win, such as push-to-talk, keeps the tap. Ctrl, Alt, or Shift still held when you release Win makes a shortcut instead. Tap again to close the palette.

The stock Start Menu still opens with `Ctrl+Esc` or the taskbar's Start button.

## Requirements

You need Windhawk to run the mod. To open the palette with a tap, Command Palette must also be running.

- Windows 11
- [Windhawk](https://windhawk.net/) 2.0 or later, from [its releases](https://github.com/ramensoftware/windhawk/releases)
- [PowerToys Command Palette](https://learn.microsoft.com/windows/powertoys/command-palette/overview), running

## Install

Releases are tags on `main`, and the mod's `@version` reads the last release, listed on the [releases page](https://github.com/HaydenReeve/WindhawkPal/releases).

Clone the repository, or download the source of a release. The mod is the `.wh.cpp` file in [`src/`](src/), and it installs through the Windhawk UI or the Windhawk CLI. Releases up to v1.1.0 keep the file in `mods/`, so use that path in the CLI command below.

### Windhawk UI

This method uses only the Windhawk window.

1. Create a new mod in Windhawk.
2. Replace the template with the contents of the mod's `.wh.cpp` file.
3. Compile the mod.

### Windhawk CLI

Run the command from an elevated shell in the repository root, with Windhawk's install folder on `PATH`.

```powershell
windhawk-cli mod install --file src\replace-start-with-command-palette.wh.cpp
```

The mod starts working at once, with no Explorer restart.

## Settings

Each setting appears on the mod's Settings tab in Windhawk, under the name in the table. From an elevated shell, the CLI sets any key as a `key=value` pair.

| Key | Settings tab | What it does |
| --- | --- | --- |
| `action` | Action | What a Win tap does: `palette` opens Command Palette, and `command` runs a command. |
| `pageHotkey` | Page hotkey | A Command Palette command hotkey that opens a page, such as an extension's search. Empty opens the palette's home page. |
| `paletteHotkey` | Palette hotkey | Command Palette's activation hotkey, as set in Command Palette. A tap sends it to close the palette while the palette is in front. |
| `command` | Command | The program, file, folder, or URI a Win tap opens when `action` is `command`. |
| `arguments` | Arguments | Arguments passed to the command. |
| `mouseInput` | Mouse input | How the mod sees mouse clicks: `hook` uses a low-level mouse hook. `rawInput` uses Raw Input, which never delays the mouse, but only one mod in Windhawk's UI access process can use it. |
| `bounceGuard` | Bounce guard | For a Win switch that bounces: `on` joins a Win press that follows a Win release within a short window to the press before it. A tap then waits out that window before it acts. Every Win press and release still reaches Windows. |

```powershell
windhawk-cli mod settings set local@replace-start-with-command-palette <key>=<value>
```

A hotkey's stored form is `[ctrl+][alt+][shift+][win+]<vk>`, with the key's virtual-key code in decimal as `<vk>`, so `alt+win+32` is Alt+Win+Space.

## How it works

The mod runs in Windhawk's UI access process, so it also works while an elevated window has focus.

1. **Detect the tap.** A low-level keyboard hook keeps its own key-down table. A new key pressed while Win is down, a mouse click, or a wheel turn makes a chord, which is a Win shortcut and never opens the palette. Repeats of a key held from before the Win press don't count, so a held push-to-talk key keeps the tap. Ctrl, Alt, or Shift still held at the Win release makes a chord too. Left and right Win count alike.
2. **Mask Start.** On a tap, or a click with Win held, the hook sends an unassigned key before Windows sees the Win release. The Start Menu therefore stays shut.
3. **Summon.** The mod lets Command Palette take the foreground, then signals the palette's show event. With a page hotkey set, it sends that hotkey instead. With `action` set to `command`, it runs the command on its own thread. A tap while the palette is in front sends the palette hotkey, which closes it.
4. **Buffer and replay.** The hook keeps back the keys typed after the tap and replays them into the palette when its search box is ready. In the palette, an Enter and the keys after it wait for a short delay. This delay lets the results update first. When the palette isn't ready within about half a second, every held key, Enter included, replays to whichever window has focus.

## Limits

Check these limits when a tap doesn't do what you expect.

- While Sticky Keys is on, the mod does nothing.
- A tap opens Command Palette only while the palette is running.
- The show event and the Start mask rely on undocumented behaviour of Command Palette and Windows.
- While Windhawk's UI access process isn't running, the Win key opens Start.

## Debugging

Each symptom below lists its checks in order, from the most common cause.

### Turn on logs

Logs show what the mod sees on each tap.

1. In Windhawk, open the mod's **Advanced** tab.
2. Turn on **Debug logging** → **Mod logs**.
3. Select **Show log output**.

From an elevated shell, the CLI turns on the same logs.

```powershell
windhawk-cli mod config set local@replace-start-with-command-palette loggingEnabled true
```

| Log line | Meaning |
| --- | --- |
| `Keyboard hook failed: <error>` | The keyboard hook failed to install. The mod therefore doesn't see any Win taps. |
| `Mouse hook failed: <error>` | The mouse hook failed to install, so a Win+click counts as a tap. |
| `Raw Input registration failed: <error>` | Raw Input failed to register, so a Win+click counts as a tap. Set `mouseInput` to `hook`. |
| `Command Palette is not running` | A tap found no `Microsoft.CmdPal.UI.exe` process, so typed keys replay to the window with focus. |
| `OpenEvent failed: <error>` | The mod found Command Palette but could not open its show event, so typed keys replay to the window with focus. |
| `SendInput sent <n> of <total>: <error>` | Windows accepted only part of the mod's injected input, which covers the Start mask, hotkeys, and replayed keys. |
| `ShellExecute failed: <code>, <error>` | The `command` setting failed to open. |

### A tap does nothing

The Start Menu stays shut and the palette stays hidden.

- Check Command Palette is running. If it isn't, the log shows `Command Palette is not running`.
- Check the log for `OpenEvent failed`, which means the show event is unavailable.
- With a page hotkey set, check it matches a command hotkey set in Command Palette.
- With `action` set to `command`, check the `command` setting holds a program, file, folder, or URI, and check the log for `ShellExecute failed`.

### A second tap leaves the palette open

With `action` set to `palette`, the mod closes the palette by sending it the palette hotkey.

- Check `paletteHotkey` matches Command Palette's activation hotkey.

### Start opens instead

The Win key reaches Windows unmasked.

- Run `windhawk-cli mod list` and check the mod's line reads `enabled`.
- Check Sticky Keys is off.
- Check the log for `Keyboard hook failed`.
- Check the log for `SendInput sent`, which shows Windows blocked the mask key.

### Typed keys go missing

The keys typed after a tap go to a window other than the palette's search box.

- Check whether the palette appears within about half a second of a tap, because after that the held keys replay to the window with focus.
- Check the log for `SendInput sent`, which shows Windows blocked the replayed keys.

## Contributing

The unit tests compile the mod source against fake Windhawk headers and drive its hooks with synthetic events, so they never touch the desktop. Run them from the repository root.

```powershell
.\tests\run.ps1
```

The script uses Windhawk's bundled clang when Windhawk has it, and otherwise `clang++` on `PATH`. The `Unit tests` check runs them on every pull request.

The repository's leak guard blocks commits and pushes that hold personal or machine-specific data, and its `pre-push` hook runs the tests after the scan. Set it up once in each clone, as the [hooks README](.githooks/README.md) describes. The shared checks in [`HaydenReeve/.github`](https://github.com/HaydenReeve/.github) read every pull request, and a leak, a failing unit test, a new linter finding, or new text that breaks the prose rules blocks the merge.

## Layout

Windhawk loads a mod from any path, so the layout has no host exception.

- `src/`: the mod source.
- `tests/`: the unit tests, the fake Windhawk headers in `tests/shim/`, and the `run.ps1` runner.
- `tests/build/`: the test build output, ignored by git.
- `assets/readme/`: the README diagrams.
- `.githooks/`: the leak guard hooks.
- `.github/`: the unit test, code quality, prose quality, issue prose, leak guard, and Dependabot merge workflows, and the versions of the shared checks.

## Licence

The mod's licence is the GNU General Public License, version 3, in [LICENSE](LICENSE).

This trial utilizes a robust sentence — it breaks the prose rules.
