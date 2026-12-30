# Ruby Lift

A free saturator, EQ, compressor and clipper in one plugin for Mac. **Mix** is for tracks and buses, **Master** is for finished songs. VST3, Audio Unit and standalone app.

![The Ruby Lift Mix window](docs/mix.png)
![The Ruby Lift Master window](docs/master.png)

## Install

1. Open **Ruby Lift Installer.pkg**.
2. macOS will block it, because this free project has no paid Apple Developer certificate and is not checked (notarized) by Apple. Open **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to the installer's name.
3. Follow the steps, then restart your music app and rescan plugins.

You need macOS 13 or later, on an Apple silicon or Intel Mac. Nothing goes online: no account, activation or tracking.

To remove it, run **Uninstall Ruby Lift.command**. Presets you saved yourself are kept.

## Controls

| Control | What it does |
|---|---|
| Input, Output, Side | Level in, level out, and how loud the sides are. |
| Saturator | Amount adds warmth and density. Even to odd moves between rounder and edgier harmonics. |
| EQ | Lifts the lows and highs by up to 4 dB, each with three curves. |
| Compressor | Thick, Glue, Punch and Slam react differently. Advanced opens attack, release, ratio and knee. |
| Clipper | Trims peaks at the ceiling. Mid only leaves the sides alone. |
| Order | Four ways to arrange the modules. |
| Listen | Hear everything, the middle, the sides, or only what the plugin changes. |
| Zero latency | No delay, for recording and playing live. |

Click a module's name to switch it off. Double-click a knob to type a value, hold Shift for fine moves, Alt-click to reset.

The clipper holds the final level under the ceiling when it is the last module and Mid only is off.

## Build it yourself

`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`, then `Installer/build-pkg.sh build dist` on a Mac.

## Licence

AGPLv3, see `LICENSE`. Built with [JUCE](https://juce.com). Tenor Sans and Barlow fonts under the Open Font License, in `Assets`.
Original code and artwork. Not connected to or endorsed by Acustica Audio.
