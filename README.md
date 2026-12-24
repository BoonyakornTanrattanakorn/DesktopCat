# DesktopCat

A small pixel-art cat that lives on the Windows desktop, behind your windows and in front of your icons.

## Run

Start `build\DesktopCat.exe`. It needs no installer or other files. Press Win+D to see the desktop.

| Do this | Result |
|---|---|
| Drag the cat | Pick it up and drop it |
| Drop it into the pot | Smoke, then a big cat for 20 seconds |
| Drag or throw the ball | The cat chases it |
| Ctrl+Alt+L | Laser on or off; the cat hunts the dot |
| Ctrl+Alt+C | Clicks pass through the cat |
| Ctrl+Alt+H | Hide or show everything |
| Right-click the cat or the tray icon | Menu: volume, size, start with Windows, exit |

Settings are in `%APPDATA%\DesktopCat\settings.ini`. Change them while the app is closed.

## Build

Needs Visual Studio or its Build Tools with the C++ workload. In PowerShell:

```powershell
.\build.ps1         # builds build\DesktopCat.exe
.\build.ps1 -Test   # also runs the tests
```

`--log <file>` writes state changes and `--exit-after <seconds>` closes the app by itself.

## Replace art and sounds

- **Try without building:** put files with the same names in `assets\sprites` or `assets\sounds` next to the exe, then restart it.
- **Make permanent:** replace them in this project's `assets` folder and build again.
- **Check sprites:** `python tools\check_art.py <folder>` (needs Pillow).

All current art and sounds are generated placeholders. [docs/ART_ASSETS.md](docs/ART_ASSETS.md) is the brief for the artist, with ready-to-paste Gemini prompts in section 11 (`tools\import_sprites.py` turns the pictures into sprites), and [docs/DESIGN.md](docs/DESIGN.md) describes the behaviour and the code.
