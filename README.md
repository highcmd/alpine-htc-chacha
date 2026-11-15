# Alpine Linux on the HTC ChaCha (A810e)

Turns an HTC ChaCha (the 2011 "Facebook phone" with a QWERTY keyboard) into a
small Linux terminal: plain Alpine Linux 3.24 (armhf) on the SD card, booted by
a patched HTC kernel from the phone's boot partition. Framebuffer console with
80×26 characters, the hardware keyboard, WiFi, SSH, tmux, vim. Optionally X on the
framebuffer with i3 or XFCE (see [Desktop: i3 and XFCE](#desktop-i3-and-xfce)).

postmarketOS dropped armhf in June 2026, so this is plain Alpine with its own
kernel build and initramfs.

![fastfetch on the ChaCha](fastfetch-chacha-color.png)

## What works

| | |
|---|---|
| Kernel | 2.6.39.4-chacha-alpine (really HTC's 2.6.35 with a bumped version), gcc 4.7 from AOSP |
| Boot | boot partition (NAND) → initramfs → `switch_root` to the SD card (ext4), about 60 s |
| Screen | fbcon 480×320, 16 colours, Terminus fonts from 6×12 (80×26) to 16×32; brightness |
| Keyboard | own keymap (FN = printed symbols, SYM = Ctrl, green call key = Esc), held-key repeat |
| Touch keys | Home / Menu / Back / Search under the screen → Ctrl+B / Tab / Esc / Ctrl+R |
| WiFi | BCM4329, 2.4 GHz, WPA/WPA2-PSK and open networks, scan/connect menu |
| USB | RNDIS network: phone `172.16.42.1`, computer `172.16.42.2`, SSH by key, NAT for internet |
| Power | battery voltage, screen/keyboard backlight off when idle, power key: screen off / hold 3 s to power off |
| X (optional) | Xorg fbdev with i3 (keyboard only) or XFCE (touchscreen as the mouse), no GL |
| Other | CPU speed (245-800 MHz, governor), vibration motor; bonus: Doom and Cataclysm: DDA 0.D (see the end) |
| Not working | touchscreen on the console (it works under X and as the four keys), audio, telephony, GPS, camera, 5 GHz, RTC (clock comes from NTP) |

## Before you start

- **Unlocked bootloader** (HTCdev unlock): the HBOOT screen must show `*** UNLOCKED ***`.
  S-ON is fine. Tested on two phones: `CHACHA PVT SHIP S-ON RL` with HBOOT 1.10.0000, and
  a factory-reset stock phone with HBOOT 1.13, unlocked through htcdev.com
  (`fastboot oem get_identifier_token`, then `fastboot flash unlocktoken Unlock_code.bin`).
- **Android with USB debugging**, for the backup. The WiFi firmware is copied from your
  phone because it may not be redistributed. Root (e.g. CyanogenMod, with busybox) is
  optional: without it the backup reads the partitions from Alpine booted into RAM.
- **A microSD card** of 1 GB or more. It is erased.
- **A Linux computer**; tested on Debian 13 (x86_64).
- Flashing replaces Android's kernel on the boot partition, so Android stops starting
  until you put the backup back (`restore`). Android's system and data partitions are not
  touched.
- The guided script below runs the same commands that were used during development, and the
  second phone was installed with its help (backup without root, then the remaining steps). Read
  what each step does before you confirm it.

Host packages (Debian/Ubuntu):

```sh
sudo apt install adb fastboot mkbootimg git curl gcc make perl python3 \
    e2fsprogs qemu-user-static binfmt-support netcat-openbsd
```

`qemu-user-static` runs ARM binaries during the build (the helper tools are compiled in an
armhf chroot); `/proc/sys/fs/binfmt_misc/qemu-arm` must exist.

You also need an SSH key (`~/.ssh/id_ed25519.pub`, or set `AUTHORIZED_KEYS=file`): it is
the only way to log in over the network.

## Installation

`scripts/chacha-install.sh` walks through the installation one step at a time. Every step
that writes to the phone asks you to type a confirmation word, and `boot` and `flash` refuse
to run without a verified backup.

```sh
git clone https://github.com/highcmd/alpine-htc-chacha.git
cd alpine-htc-chacha

scripts/chacha-install.sh check      # host tools; phone on Android with adb (root optional)
scripts/chacha-install.sh backup     # WiFi firmware + boot/recovery partitions, verified
scripts/chacha-install.sh build      # kernel, boot image, rootfs (asks for sudo)
scripts/chacha-install.sh boot       # boot Alpine from RAM, nothing is written
scripts/chacha-install.sh sd-format  # new SD card: one partition (erases the card)
scripts/chacha-install.sh sd-write   # rootfs onto the card (erases the card)
scripts/chacha-install.sh boot       # again: now Alpine starts from the card
scripts/chacha-install.sh flash      # make it permanent: boot image onto the boot partition
```

To go back to Android: `scripts/chacha-install.sh restore`.

**Without root** the order changes: `check`, then `build` needs the WiFi firmware first, so
run `backup` twice. The first run copies the firmware with plain `adb pull` and stops
because there is no boot image yet; after `build`, the second run boots Alpine into RAM
(`fastboot boot`, nothing is written) and reads the partitions over the USB network. The
phone then already runs Alpine, so continue with `sd-format`.

**A second phone:** `BACKUP=backup-phone2 scripts/chacha-install.sh backup` keeps its backup
in its own directory; `restore` must be given the same `BACKUP=`. Each phone's boot and
recovery partitions belong to that phone only. Both phones use the same address
(172.16.42.1), so give each one its own `known_hosts` file in `~/.ssh/config`.

The script finds the phone in fastboot mode by any line from `fastboot devices`: HBOOT 1.10
prints `SERIAL<tab>fastboot`, HBOOT 1.13 leaves the word `fastboot` out.

### The USB network on the computer

The phone appears as a USB network interface with a fixed MAC address
(`02:c4:a0:00:00:01`). With NetworkManager, create a profile once, otherwise it removes a
manually set address:

```sh
sudo nmcli con add type ethernet con-name chacha-usb ifname '*' \
    802-3-ethernet.mac-address 02:C4:A0:00:00:01 \
    ipv4.method manual ipv4.addresses 172.16.42.2/24 ipv4.never-default yes \
    ipv6.method disabled
ping 172.16.42.1
```

Without NetworkManager: `sudo ip addr add 172.16.42.2/24 dev enx02c4a0000001`.

Internet for the phone over USB (after each reboot of the computer):
`sudo config/host-usb-nat.sh`. The phone's USB route has metric 500, so WiFi wins when
it is connected.

### Building in Docker

The `build` step can run in a container instead, on any Linux host with Docker; the host
then needs only `adb`, `fastboot` and `nc` for the other steps. Run `backup` first: the
build needs the WiFi firmware in `recon/firmware/`.

```sh
docker build -t chacha-build .
docker run --rm --privileged -v "$PWD":/src \
    -v ~/.ssh/id_ed25519.pub:/key.pub:ro -e AUTHORIZED_KEYS=/key.pub chacha-build
```

The results land in `out/` and `work/` of your checkout, owned by you. `--privileged` is
needed because the rootfs step uses a chroot with `/dev` and `/proc`, a loop mount, and
qemu through binfmt_misc. If the host has no `qemu-arm` binfmt entry, the container
registers one; binfmt_misc is shared with the host, so it stays until the host reboots. Any
other command runs the same way, e.g. `... chacha-build scripts/build-kernel.sh`, or
`... -it chacha-build bash` for a shell. Tested on Debian 13 with Docker 29.

### What the steps do

1. **backup** copies `/system/etc/firmware/fw_bcm4329*.bin` to `recon/firmware/` and the
   boot (`mtd2`, 3407872 B) and recovery (`mtd1`, 5242880 B) partitions to `backup/`
   through their read-only device nodes. The old adbd has no `exec-out` and turns LF into
   CRLF, so the data goes through `busybox base64`. Each file is checked against a
   SHA-256 computed on the phone; the sums go to `backup/SHA256SUMS`. Both directories
   are in `.gitignore`. Without root, the firmware comes through `adb pull` (it is
   world-readable, two copies compared) and the partitions through the initramfs rescue shell
   of Alpine booted into RAM (`cat /dev/mtd2ro | base64` over `nc`, checked the same way).
2. **build** runs `scripts/fetch.sh` (AOSP arm-eabi-4.7 toolchain, kernel source,
   Alpine busybox-static, apk.static), `scripts/build-kernel.sh` (→ `out/zImage`,
   `out/bcm4329.ko`), `scripts/build-bootimg.sh` (→ `out/boot-alpine.img`) and
   `scripts/build-rootfs.sh` (→ `out/rootfs.ext4`, 512 MB, grown to the whole partition on
   first boot).
3. **boot** reboots into the bootloader and runs `fastboot boot`, which only loads the image
   into RAM. With no rootfs on the card, the initramfs stays in a rescue shell:
   `nc 172.16.42.1 23`.
4. **sd-format** / **sd-write** partition the card and stream the gzipped image over the USB
   network into `dd` on the phone, then compare SHA-256 of the card with the image. (Writing
   through Android's USB mass storage froze the phone, hence the network.)
5. **flash** runs `fastboot flash boot out/boot-alpine.img`. Check the written image with
   `ssh root@172.16.42.1 "cat /dev/mtd2ro | head -c $(stat -c %s out/boot-alpine.img) | sha256sum"`
   against `out/boot-alpine.img.sha256`.

## Using it

The console logs in as root automatically on the phone. Over USB: `ssh root@172.16.42.1`.

### Keyboard

| Key | Gives |
|---|---|
| FN + key | the printed symbol: digits 1–9, `( ) ! $ % & @ / _ - + = ' " :` |
| FN + V / FN + Y | `^` / `<` |
| Shift+FN + Y | `>` |
| FN + SYM / `,` / `?` / `.` / Tab | `0` / `#` / `;` / `:` / `*` |
| Shift+FN + Q A W S E D | `[ ] { } < >` |
| Shift+FN + T G U J K V | `\| \ ~ ` ^ €` |
| SYM | Ctrl |
| green call key | Esc |
| red call key | Alt (Meta) |
| Facebook key | `\|` |
| FN + arrows | PgUp / PgDn / Home / End |
| Shift + ↑/↓, Vol± | console scrollback |
| FN + DEL | Delete |
| Power | short press: screen off/on; hold 3 s: power off |
| Power + Vol Up + Vol Down | reset |

The keymap is generated by `config/gen-keymap.py`
(`python3 config/gen-keymap.py > /etc/keymaps/chacha.map; loadkeys /etc/keymaps/chacha.map`).
Ctrl+S / Ctrl+Q flow control is off on the console, so SYM+S does not freeze it.

Phones with a French or German CID (e.g. Vodafone FR, `VODAP204`) can still have QWERTY keys.
The kernel used to swap the letters by CID alone; now it follows the `keycaps` value HBOOT
passes, so the AZERTY/QWERTZ swaps happen only on phones whose keycaps are not `qwerty`.

The touch keys under the screen are set in `/etc/conf.d/chacha-touchkeys` (Linux key codes,
`+` joins a combination: 183 = SYM/Ctrl, 231 = Esc, 15 = Tab).

### chacha-config

`chacha-config` is a menu for the phone's settings, on the console or over SSH. It uses
ncurses menus (`dialog`): the arrows or an item's letter move, Enter chooses, the green call
key (Escape) goes back, Tab moves between the buttons.

![chacha-config](chacha-config.png)

- `w` scan for WiFi networks, choose one, enter the password, connect; the last item is a
  hidden network. `z` saved networks (remove). `s` connection status.
- `f` console font: Terminus regular or bold (ISO 8859-2) from 6×12 to 16×32, plus a few
  others, each shown with the columns × rows it gives. The font is applied at once and
  reverts after 20 s unless confirmed with Yes.
- `p` screen brightness (reverts after 15 s unless confirmed), keyboard backlight, touch-key
  backlight, and the idle time after which all backlights go off. The key or touch that
  wakes the screen is not typed.
- `r` held-key repeat: delay and rate (the keypad driver has none of its own).
- `b` battery: voltage, status, charger, current, temperature. The kernel's percentage
  follows the original 1250 mAh cell's curve, so the voltage is the better guide with
  another battery (about 4.2 V full, 3.4 V empty).
- `c` CPU speed: power save, auto (by load, the default) or maximum, and a 480 or
  800 MHz limit. Kept across reboots by the `chacha-cpu` service
  (`/etc/conf.d/chacha-cpu`).
- `v` vibration test. The motor is `/sys/class/timed_output/vibrator/enable`
  (`echo 500 >` vibrates for 500 ms).

Settings are kept in `/etc/conf.d/` (`chacha-backlight`, `chacha-idle`, `chacha-cpu`,
`consolefont`) and in `/etc/wpa_supplicant/wpa_supplicant.conf`.

### chacha-ssh

`chacha-ssh` keeps a list of SSH servers (name, address, port, login, password) and connects
to the one chosen from the menu; the menu also adds and deletes entries. The first connection
to a server accepts its host key, later ones check it. Passwords are given to ssh through
`sshpass`; an empty password means key login.

The list is `~/.config/chacha-ssh/servers`, readable by its owner only, but the passwords in
it are plain text. Where you can, install a key instead (`ssh-keygen`, then `ssh-copy-id`)
and leave the password empty.

### WiFi by hand

```sh
wpa_passphrase "SSID" >> /etc/wpa_supplicant/wpa_supplicant.conf   # type the password
rc-service wpa_supplicant-chacha restart
wpa_cli -i wlan0 status
```

2.4 GHz only. The regulatory country is set in `/etc/conf.d/wifi-country` (default `PL`,
channels 1–13): set your own country code there.

### Desktop: i3 and XFCE

X runs on the framebuffer through Xorg's fbdev driver. There is no GL (the GPU needs
Android's libraries) and the screen is refreshed by a helper 10 times a second, so it is
fine for terminals and simple programs, not for video. `chacha-x` sets everything up and
works from the console or over SSH; closing the program (or leaving i3/XFCE) ends X and
brings the console back.

**i3** (keyboard only):

```sh
apk add xorg-server xf86-video-fbdev xf86-input-evdev xinit \
    xterm font-misc-misc font-alias i3wm i3status dmenu
chacha-x            # i3; chacha-x xterm runs only an xterm, for a first test
```

The i3 Mod key is the **Facebook key**. Workspaces are on letters, because digits need FN:

| Keys | Action |
|---|---|
| Mod + Enter | xterm |
| Mod + d | dmenu (program launcher) |
| Mod + arrows / Mod + Shift + arrows | focus / move a window |
| Mod + h / v | split horizontally / vertically |
| Mod + f / s / t / e | fullscreen / stacking / tabbed / split layout |
| Mod + q w r | workspace 1 2 3 (with Shift: move the window there) |
| Mod + Shift + c | close the window |
| Mod + Shift + e | leave i3 (and X) |

The X keymap (`/etc/X11/chacha/keymap.xkb`) is the console keymap translated by
`python3 config/gen-keymap.py --xkb`: the same FN symbols, SYM = Ctrl, red call = Alt,
green call = Escape, Facebook = Super. The touch keys under the screen keep their console
meaning. The i3 configuration is `/etc/X11/chacha/i3.config`.

**XFCE** (touchscreen as the mouse):

```sh
apk add xorg-server xf86-video-fbdev xf86-input-evdev xinit font-misc-misc font-alias \
    xfce4 xfce4-terminal dbus dbus-x11 adwaita-icon-theme
chacha-x xfce
```

Alpine's GTK stack expects a much newer kernel than the ChaCha's, so XFCE needs three
helpers from `tools-src/`, built on the phone (`apk add build-base gdk-pixbuf-dev
librsvg-dev` first):

- `build-gdk-pixbuf.sh`: gdk-pixbuf without glycin (glycin needs `memfd_create`, kernel 3.17),
  installed to `/usr/local/lib`. Without it GTK loads no images at all.
- `pixbufloader-svg.c`: an SVG loader on top of librsvg, for symbolic icons and the wallpaper.
  Copy the `.so` into `$(pkg-config --variable=gdk_pixbuf_moduledir gdk-pixbuf-2.0)` and run
  `gdk-pixbuf-query-loaders --update-cache`.
- `oldkernel-compat.c`: an `LD_PRELOAD` shim for musl calls this kernel rejects
  (`faccessat2`, `statx`, `AT_NO_AUTOMOUNT`); without it GLib thinks existing files are
  missing. Install it as `/usr/local/lib/liboldkernel-compat.so`; `chacha-x xfce` preloads
  it when it is there.

The build commands are at the top of each file. `/etc/X11/chacha/xdg/` holds defaults for
the small screen (one 20-pixel top panel, small fonts, keyboard shortcuts); anything in
your own `~/.config/xfce4` wins.

The touchscreen speaks the old multitouch protocol A, which X cannot use, so
`chacha-touchmouse` turns it into a uinput pointer: the first finger is the pointer, touching
is the left button. The touch keys under the screen keep working. If the pointer is off,
run `xinput_calibrator` (`chacha-x xinput_calibrator`) and pass the result as
`TOUCH_CAL="minx maxx miny maxy" chacha-x xfce`.

Settings for `chacha-x`: `FLUSH_MS=50` refreshes the screen faster (default 100 ms, more
CPU), `TOUCH_YMIN=N` is the raw Y where the touch-key strip starts (default: from
`/etc/conf.d/chacha-touchkeys`).

### Rescue

- Shell without SSH: `nc 172.16.42.1 23` (started before OpenRC).
- To the bootloader from Alpine: `reboot-bootloader`.
- Hung phone: Power + Vol Up + Vol Down resets it while the kernel still runs; a hung
  kernel needs the battery taken out (Power alone does not reset).

## Notable problems solved

1. musl's TLS register access needs `HAS_TLS_REG` on this ARMv6K core, otherwise every
   Alpine program segfaults.
2. `DEVTMPFS` hangs this kernel at boot; printk to fbcon deadlocks msm_fb (`console=null`).
3. No `getrandom()`: haveged starts before OpenRC, otherwise sshd and boot wait for minutes.
4. HTC's kernel sets `dirty_writeback_interval` to 0 until Android's early-suspend, so
   without `vm.dirty_writeback_centisecs = 500` an unclean reboot loses every file written
   since boot.
5. OpenRC services that fail on 2.6.35 (`checkpath` through the `/var/run` symlink, ambient
   capabilities) have replacements: `wpa_supplicant-chacha`, `ntpd-legacy`.
6. The keypad driver has no autorepeat; `chacha-idle` repeats held keys by writing events
   back into the input device. It also sends no `EV_SYN`, which X's evdev driver waits for,
   so `chacha-idle` writes one after each key.
7. msm_fb updates the panel only on `FBIOPAN_DISPLAY`; Xorg's fbdev driver only writes to
   the mapped framebuffer, so `chacha-fbflush` pans it periodically.

The full engineering log, including dead ends, is in [NOTES.md](NOTES.md); the phone's
reconnaissance in [recon/SUMMARY.md](recon/SUMMARY.md).

## Repository

```
scripts/chacha-install.sh   guided installation (start here)
scripts/                    fetch, build-kernel, build-bootimg, build-rootfs, write-sd, build-cdda, build-doom
kernel/                     patch and .config for Marvellousteam/android_kernel_htc_msm7227@kk
initramfs/                  /init and the initramfs file list
config/rootfs-overlay/      files copied onto the rootfs (OpenRC services, chacha-config, ...)
config/gen-keymap.py        console keymap generator (--xkb: the same keymap for X)
config/fbdoom-chacha.patch  fbDOOM changes for the ChaCha (screen, keys)
config/host-usb-nat.sh      internet for the phone through the computer
Dockerfile, docker/          build environment (see "Building in Docker")
tools-src/                  chacha-idle, chacha-touchkeys, wlpriv, reboot-bootloader (C);
                            for X: chacha-fbflush, chacha-touchmouse, and the XFCE helpers
                            oldkernel-compat.c, pixbufloader-svg.c, build-gdk-pixbuf.sh
config/rootfs-overlay/etc/X11/chacha/   X keymap, i3 and XFCE defaults (used by chacha-x)
recon/                      what the phone reported under Android (no identifying data)
NOTES.md                    engineering log
```

`work/`, `out/`, `backup/`, the WiFi firmware and the raw dumps from the phone (which contain
its IMEI, serial number and MAC address) are in `.gitignore`.

## License

MIT (see [LICENSE](LICENSE)), except `kernel/`, which is a patch and configuration for the
Linux kernel and is GPL-2.0 like the kernel (see [kernel/LICENSE](kernel/LICENSE)), and
`config/fbdoom-chacha.patch`, which is GPL-2.0 like fbDOOM.

## Bonus: Doom

![Doom on the ChaCha](doom-chacha.png)

[fbDOOM](https://github.com/maximevince/fbDOOM) draws straight to the framebuffer, so no X
or SDL is needed. `config/fbdoom-chacha.patch` makes it fill the screen (480×300), updates the
panel by panning (msm_fb ignores plain writes), uses the ChaCha's keys and restores the console
on exit. `scripts/build-doom.sh` compiles it with the armhf chroot of the Cataclysm build
(qemu, no root, a minute) and fetches the freely distributable Doom 1.9 shareware `doom1.wad`.

```sh
scp out/fbdoom root@172.16.42.1:/usr/local/bin/
ssh root@172.16.42.1 mkdir -p /usr/share/games/doom
scp out/doom1.wad root@172.16.42.1:/usr/share/games/doom/
```

Run `doom` on the console (over SSH it opens a free virtual terminal and switches to it).
Other IWADs in `/usr/share/games/doom` work too: `doom freedoom1.wad` (`apk add freedoom`).

| Key | Action |
|---|---|
| arrows | move and turn |
| SYM | fire |
| Space | use (doors, switches) |
| Shift | run |
| red call + arrows | strafe; `,` and `.` strafe too |
| FN + w e r s d f z | weapons 1–7 (the digits printed on those keys) |
| Tab | map |
| green call | menu; Enter selects, `y` confirms quitting |

There is no sound (the phone has no ALSA driver, see the audio notes in NOTES.md).

## Bonus: Cataclysm: Dark Days Ahead

`sudo scripts/build-cdda.sh [VERSION]` builds the curses version of the game in an Alpine
armhf chroot under qemu (several hours) and makes `out/cataclysm-VERSION-armhf.tar.gz`.
0.8, 0.A and 0.D (the default) build. On the phone 0.D starts its menu in seconds, creates
a world in about 2.5 minutes and uses about 120 MB of RAM.

```sh
ssh root@172.16.42.1 apk add ncurses-libs ncurses-terminfo-base libintl libstdc++
ssh root@172.16.42.1 'tar -xzf - -C /opt' < out/cataclysm-0.D-armhf.tar.gz
```

Run it with `cataclysm`. It needs at least 80×24, so pick the 6×12 font on the phone's console.
