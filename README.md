# Linux on the HTC 10

Mainline Linux and a full mobile desktop on the **HTC 10** (codename *pme*, Qualcomm Snapdragon 820 / MSM8996, Adreno 530).

The phone runs **Linux 6.19.5** (based on [msm8996-mainline](https://github.com/msm8996-mainline/linux)) with **Nura v26.12**, a postmarketOS-based system with the Phosh mobile desktop, as its everyday system. A restart lands in Nura in about 30 seconds. An older port on HTC's own 3.18 kernel stays in the recovery partition as a rescue system.

This repository has the source code, kernel patches, configuration and build scripts. It has no ready-made images, no firmware and no personal settings.

## What works

| Part | State | Notes |
|---|---|---|
| Screen (1440×2560, dual DSI command mode, Himax HX8396-C2) | works | own panel driver, smooth 60 Hz |
| Touch (Synaptics RMI4) | works | faster F12 reading |
| Graphics (Adreno 530) | works | freedreno with patched Mesa 26.3.2, GTK 4 and Phosh drawn on the GPU |
| Processor | works | all four cores at 1478/1824 MHz |
| Wi-Fi | works | |
| Bluetooth | works | pairing not fully tested |
| Loudspeaker (NXP TFA9888) | works | own driver around HTC's calculation code |
| Headphones and microphones (Qualcomm WCD9335) | works | 24-bit headphone path, Class-H Hi-Fi mode, jack detection |
| Cameras (Sony IMX377 back, Samsung S5K4E6 front) | works | libcamera software ISP with own autofocus, exposure and white balance |
| Sensors (sensor hub) | works | screen rotation, automatic brightness |
| Fingerprint sensor | home button only | |
| Touch buttons and their lights | works | |
| Vibration | works | within HTC's voltages |
| Battery and charging | works | the reading jumps after a restart on the charger |
| Notification light | works | amber while charging, green when full |
| AirPlay 2 and Spotify Connect receivers | works | shairport-sync and spotifyd, one player at a time |
| GPS | not tested | modem started for GPS only |
| Calls, texts, mobile data | no | |
| Video out over USB-C | no | hardware known (ANX7816 and an Analogix USB-C chip) |
| Suspend | switched off on purpose | |

## Layout

| Folder | What it is |
|---|---|
| `kernel-6.19/patches` | the patch series against msm8996-mainline 6.19.5 (device tree, panel, DSI, a5xx, clocks, touch, sound) |
| `kernel-6.19/config` | kernel configuration and the scripts that set it |
| `kernel-6.19/modules` | own modules: battery, touch buttons and lights, vibration, sound card, speaker amplifier, WCD9335, cameras, sensor hub, Bluetooth, fingerprint, modem start, CPU speeds |
| `kernel-6.19/boot` | the start-up system in the boot image (init, screen and storage set-up) and the scripts that pack and test the image |
| `nura` | everything installed into Nura: start-up and stop of the desktop, sound, cameras, sensors, Wi-Fi, light, AirPlay and Spotify Connect, Settings and Phosh fixes |
| `mesa` | Mesa patches and build scripts |
| `android-3.18` | the first port on HTC's 3.18 kernel (patches, postmarketOS package files, tools to install and to restore Android) |
| `build` | `alp.sh`, the Alpine build environment used for everything (bubblewrap) |
| `tools` | measuring tools used during the port |

The scripts were written for one development set-up (a build computer with `~/htc10-linux`, the phone reachable over SSH as `nura.local` on port 2222). Expect to adjust paths before you use them.

## Before you try this

- The bootloader has to be unlocked. Unlocking erases the phone.
- **Never write to the modem or security partitions.** Patch 0009 makes the kernel refuse writes to every partition of the internal storage except partition 63, where Nura lives. Keep it.
- Keep a full backup of your partitions before you start. `android-3.18/tools/restore-android.sh` brings Android back.
- Never run firmware updaters for the touchscreen or the touch buttons.

## Related

- [super-90s-bass-enhancer](https://github.com/vincentvega478/super-90s-bass-enhancer): the Headphones app with classic bass and sound enhancer styles, made for this phone.

## Licences

The kernel patches and modules are GPL-2.0, like Linux (`COPYING`, `LICENSES/`). The Mesa patches follow Mesa's MIT licence. Code taken from HTC's kernel sources keeps its GPL-2.0 licence. Everything else here is GPL-2.0 too, unless a file says otherwise.
