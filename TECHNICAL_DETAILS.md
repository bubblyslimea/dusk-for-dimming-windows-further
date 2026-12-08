# a little more about Dusk

Dusk 1.4.0 · Riri Fujiwara · 64-bit Windows 10 version 1607 or later, or Windows 11

i wanted to keep the dimming when i switched windows, especially at night

the tricky part was getting three different levels out of a Windows filter that applies to the whole desktop

## which slider should i use?

| where | what changes |
| --- | --- |
| Monitors | the software dimming on one desktop display, from 0% to 90% |
| Desktop | the same dimming on every display, replacing your individual levels |
| Cookie | your dimming stays the same, and the button opens my Ko-fi in your browser |

for separate sliders, choose **Extend** in Windows display settings

duplicated displays share one picture and one slider, and **identify** puts a number on each desktop display for a moment

Dusk shows three sliders per page and handles up to 32 desktop displays

### what happens at 20%, 35% and 50%?

Dusk takes the lowest amount first, so all three screens get 20% dimming from a single RGB transform through [MagSetFullscreenColorEffect](https://learn.microsoft.com/windows/win32/api/magnification/nf-magnification-magsetfullscreencoloreffect)

white starts at 100% of the signal and ends up at 80%, 65% and 50% respectively

that leaves the second screen needing 65/80 of the shared result, and the third needing 50/80

those ratios describe a digital signal, and the light you see depends on your panel and its settings

on compatible SDR outputs Dusk tries a temporary [gamma ramp](https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-setdevicegammaramp) for the remaining difference

Dusk skips HDR, unknown color modes and existing non-neutral curves, checks what the driver returns and leaves an adjustment alone if another app has taken it over

an active filter or curve gets checked every 2.5 seconds

a driver can still ignore an adjustment, even when a call appears to succeed

### why does Alt+Tab sometimes look brighter?

if there's some dimming left to do, Dusk uses two click-through windows on that screen

each covers half the screen and carries the [Windows non-fullscreen flag](https://learn.microsoft.com/windows/win32/api/shobjidl_core/nf-shobjidl_core-itaskbarlist2-markfullscreenwindow) so the taskbar can come forward

the app switcher and exclusive fullscreen games can still appear above the extra shading

if you're trying to track this down, try matching the levels in **Desktop** first

with a working shared filter and equal levels, Dusk needs no shading windows

if a color utility and Dusk disagree, right-click the moon and uncheck **use temporary SDR color curves**

## what about my monitor's own brightness?

Dusk 1.4.0 only dims the image Windows sends to your screens

i took out the **Hardware** tab and the DDC/CI calls that could read or change a monitor's brightness setting

if you used **apply** in an older version, your monitor may still remember that setting

you can change it in the monitor's own menu

## what Dusk remembers

keep `Dusk.ini` beside `Dusk.exe` in a folder you can write to

| choice | where it lives |
| --- | --- |
| each screen's level | `[Displays]` under a hash of the display interface path, with the Windows display name as a fallback |
| shared default and SDR curves | `[Desktop]` under `Dim` and `UseCurves` |
| start minimized | `[Startup]` under `MinimizeToTray` |
| start with Windows | `Dusk - Display dimming.lnk` in your Windows account's Startup folder |

both startup switches start off and you can use either one on its own

the shortcut launches this copy with `--dusk-login`, which lets a second sign-in launch leave an existing copy quietly in the tray

a second manual launch opens the existing window

if the tray takes a while, Dusk retries the moon icon and shows its window after about 15 seconds if the icon still won't appear

changing ports or display drivers can change a screen's saved identity

### updating, moving or removing Dusk

- **updating** · quit from the tray, replace `Dusk.exe` in the same folder and keep `Dusk.ini`
- **moving** · turn off **Start with Windows**, move the folder, then enable it again from the new location
- **removing** · switch off **Start with Windows**, quit from the moon icon and delete the folder when you're ready

### if the screen gets too dark

**Ctrl + Alt + 0** uses the number row, and **reset all** in the tray works if another app already has that shortcut

to skip saved levels once, quit Dusk first and hold **Shift** as you open it

**Esc** hides the controls, so use **quit and clear dimming** from the tray to restore the temporary adjustments Dusk still owns

ending the process abruptly can leave a temporary adjustment in place until Windows resets it

## credits and privacy

i put the links together under **Settings → credits**, the same place i'd look for them in [Riri's Notation](https://github.com/bubblyslimea/riris-notation)

- **Riri Fujiwara** opens [my GitHub profile](https://github.com/bubblyslimea)
- **inspired by Dimmer** opens [Nelson Pires' original app](https://www.nelsonpires.com/software/dimmer)
- **Discord** copies `mushyslimea` to your clipboard, and you decide whether to send a message
- **Dusk on GitHub** opens [the project](https://github.com/bubblyslimea/dusk-for-dimming-windows-further) where you can read the code or tell me about a bug

the **Cookie** tab draws the little cookie locally

only the **give riri a cookie on Ko-fi** button opens [my Ko-fi](https://ko-fi.com/ririfuji) in your browser

support is optional and Dusk never sees your payment details

Dusk works offline and has no telemetry or automatic update checks

the three web links open in your default browser only when you choose them

i made Dusk with help from ChatGPT on the code and tests

it's an independent Windows app, the original Dimmer executable and its code aren't included

## building it

the app uses native C++17, Win32 and GDI+ with a per-monitor DPI manifest

you'll need a POSIX shell, Python 3, a host C++17 compiler for the portable tests and an x64 MinGW-w64 toolchain with `windres` for the Windows build

run these from the project root

```sh
sh source/test.sh
sh source/build.sh
python3 tools/package.py
```

the build uses `x86_64-w64-mingw32-` as the default tool prefix

if your MinGW-w64 shell already provides unprefixed `g++`, `gcc` and `windres`, use `CROSS='' sh source/build.sh`

the executable lands in `out/Dusk.exe` and the release ZIP goes into `out/` too

the Windows build is unsigned and requests normal user permissions

the linker keeps the PE subsystem at 6.2 for this MinGW-w64 runtime, the Windows 10 API target stays in place

`source/tests/check_image.py` checks the architecture, entry point, subsystem, executable sections, protection flags and checksum

the portable tests cover the dimming math, simulated monitors and driver failures, startup choices, credit actions, the Ko-fi button and control layout across nine display scales

for the README previews, run these from the project root on a machine with a C++17 compiler

```sh
g++ -std=c++17 tools/preview.cpp -o preview
./preview
```

the preview tool draws the controls using shared layout and drawing helpers with example values, so it doesn't need access to your displays

[Windows checks](docs/TESTING.md) · [runtime notices](THIRD-PARTY-NOTICES.txt)
