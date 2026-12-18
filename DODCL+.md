# DODCL+: everything Scrivani DC added

This document lists what **DODCL+** adds to [Dusted-off Dreamcast Linux](README.md) (DODCL), directory by directory. All of it is the work of **Scrivani DC**, done in late 2025 and early 2026.

The programs and libraries below were compiled **natively on a Sega Dreamcast** running DC Linux itself (SH-4, 16 MB of RAM, gcc 3.1, with swap over NFS from a DreamPi). Nothing was cross-compiled. Each package keeps its original authors' license.

The comparison base is DODCL as published upstream (commit `076ab92`). Versions are given where the binaries state them. Items that are only listed, without a description, are included as they are.

## Contents

1. [Boot disc and image tools](#1-boot-disc-and-image-tools)
2. [System startup and configuration](#2-system-startup-and-configuration)
3. [Networking and the Internet](#3-networking-and-the-internet)
4. [Development: languages, libraries and headers](#4-development-languages-libraries-and-headers)
5. [Console applications](#5-console-applications)
6. [X11 applications](#6-x11-applications)
7. [Games and emulators](#7-games-and-emulators)
8. [MAME](#8-mame)
9. [Scrivani DC's own programs (`/usr/scrv`)](#9-scrivani-dcs-own-programs-usrscrv)
10. [Documentation, manuals and translations](#10-documentation-manuals-and-translations)
11. [Original files changed](#11-original-files-changed)

---

## 1. Boot disc and image tools

| File | What it is |
|---|---|
| `IP.BIN` | Disc bootstrap, now part of the tree. Its header identifies the disc as `DCLINUX`, version 2.000, dated 2025-12-08, with the title "DODCL Build Scr: GNU/Linux on Dreamcast". |
| `0GDTEX.PVR` | Disc artwork (256×256 PowerVR texture), shown by GDEMU menus and other loaders. |
| `CDI.sh` | Builds a self-booting CDI image of the tree: an ISO with `genisoimage` (data track at LBA 11702), then a CDI with `cdi4dc`. Missing tools are downloaded, checked against pinned SHA-256 hashes, and compiled once into `~/.cache/dclinux-tools`. See the [README](README.md#making-a-disc-image). |

## 2. System startup and configuration

### NFS and swap from a DreamPi: `nfsdreampi`

| File | What it is |
|---|---|
| `usr/bin/nfsdreampi` | Script that mounts NFS and turns on swap over NFS. It adds `dreampi` (192.168.2.1, the DreamPi in classic BBA mode) to `/etc/hosts`, checks that the server answers, and mounts `dreampi:/srv/netfs/dreamcast/linux` on `/netfs` and `dreampi:/srv/netfs/dreamcast/tmp` on `/tmp`. Then it runs `mkswap /netfs/swapfile` and starts `nfsswap.sh`. It also exports the CA bundle for OpenSSL, curl and wget. Options: `-nfsserver=IP`, `-path=PATH`, `-size=BYTES` (NFS rsize/wsize, default 4096), `-noswap` and `-help`. |
| `etc/init.d/nfsdreampi` | Init script with `start`, `stop` and `restart` actions. `stop` unmounts `/netfs` and `/tmp` and turns swap off. |
| `etc/rc2.d/S21nfsdreampi` | Runs `nfsdreampi` at boot, in runlevel 2. |
| `DREAMPI-NFS.sh` | Server side, run on the DreamPi (or a Debian machine) with `sudo bash DREAMPI-NFS.sh`. It installs `nfs-kernel-server`, creates `/srv/netfs/dreamcast/linux`, `linux/tmp` and `tmp` (owner `nobody:nogroup`, mode 775), creates a 128 MB `linux/swapfile` (keeps an existing one), adds the three directories to `/etc/exports` with `*(rw,sync,no_subtree_check,no_root_squash)` unless already there, restarts the NFS server and shows `showmount -e localhost`. |

### System tools

| File | What it is |
|---|---|
| `usr/bin/dcfetch` | "LinuxDC Fetch": a neofetch-style summary with the Tux logo. It shows the user and host, kernel, uptime, shell, X server, network interface and IP (marked "BBA Mode" at 192.168.2.2), date, time and time zone, CPU (SH7750/SH7751 and its clock), GPU (PowerVR2), memory, video cable and resolution, swap, and NFS mounts. It ends with a joke fetched online. |
| `usr/bin/saopaulo` | Sets the time zone to America/Sao_Paulo (by relinking `/etc/localtime`) and shows the date. |
| `usr/bin/tokyo` | Sets the time zone to Asia/Tokyo and shows the date. |
| `usr/etc/localtime` | Time zone file under `/usr/etc`. |

### Kernel modules

**Sound, for the first time.** The Dreamcast Linux 2.4.5 kernel was released in 2001 without any sound support, and no Dreamcast Linux release had sound since. DODCL+ adds `aica_dsp`, a new driver written for this kernel: it plays sound on the AICA chip straight from its sound RAM, without ARM7 firmware, and gives programs the standard `/dev/dsp` and `/dev/mixer`. It is loaded at boot, and SDL games such as PrBoom play their sound effects with it.

| File | What it is |
|---|---|
| `lib/modules/2.4.5/misc/lan_adapter.o` | Sega LAN Adapter (HIT-0300) driver: eth0 when there is no Broadband Adapter. |
| `lib/modules/2.4.5/misc/mlcd.o` | VMU screen driver: `/dev/mlcd0..7`, Tux at boot. |
| `lib/modules/2.4.5/misc/vmu_flash.o` | VMU memory card driver: `/dev/vmu0..7`, 128 KB each. |
| `lib/modules/2.4.5/misc/aica_dsp.o` | Sound driver: OSS `/dev/dsp` and `/dev/mixer` on the AICA, for SDL programs such as PrBoom. |
| `usr/bin/text2lcd` | Writes text (4 lines of 9 characters) as a VMU screen image. |
| `usr/bin/aicaplay` | Plays test tones or a WAV file on `/dev/dsp`; `aicaplay -m` shows or sets the volume. |
| `etc/modules` | Loads the four drivers at boot. |
| `lib/modules/2.4.5/modules.dep` | Module dependencies, for when the read-only root keeps depmod from writing it. |
| `usr/share/doc/dodcl-drivers/README` | How to use the four drivers, text2lcd and aicaplay: VMU messages, clock, backup and restore of saves, sound and volume. |

The four modules above were built natively on the Dreamcast from these sources (`make` in each directory):

| Directory | What it is |
|---|---|
| `usr/src/linux-2.4.5-dc/` | The Linux 2.4.5 kernel headers needed to build modules for the DODCL+ kernel, with its configuration. Includes `linux/maple.h`, the maple bus interface of this kernel rebuilt from its code (the kernel shipped without it), and `dodcl/maple_unit.h`, helpers to reach any maple unit. |
| `usr/src/lan_adapter/` | Sega LAN Adapter driver 0.0.8-dodcl1, based on 0.0.7 (Christian Berger): built against headers that match the running kernel, with a full chip setup and interrupt-driven sending, so DHCP works at boot. |
| `usr/src/mlcd/` | VMU LCD driver mlcd 0.0.4 (Christian Berger), ported to this kernel: up to eight VMU screens as `/dev/mlcd0..7`, plus `text2lcd` (text to a 48x32 bitmap). |
| `usr/src/vmu-flash/` | New VMU memory card driver: each card is a 128 KB file `/dev/vmu0..7`, for backing up and restoring saves with `dd`. Block protocol from the vmu-flash driver of Linux 2.6 (Adrian McMenamin). |
| `usr/src/aica-dsp/` | New sound driver: `/dev/dsp` and `/dev/mixer` played by the AICA channels straight from sound RAM (no ARM7 firmware), plus `aicaplay`. |

The kernel's maple core only sees the device plugged into each port, never a VMU in a controller slot, so mlcd and vmu-flash address the VMUs themselves.

## 3. Networking and the Internet

### OpenSSL 1.0.2u

| Path | What it is |
|---|---|
| `usr/bin/openssl`, `usr/bin/c_rehash` | OpenSSL command-line tool and the certificate hash script. |
| `usr/lib/libssl.*`, `usr/lib/libcrypto.*` | Shared and static libraries (`.so.1.0.0`, `.a`). |
| `usr/lib/engines/` | Hardware engine modules: `lib4758cca`, `libaep`, `libatalla`, `libcapi`, `libchil`, `libcswift`, `libgmp`, `libgost`, `libnuron`, `libpadlock`, `libsureware`, `libubsec`. |
| `usr/include/openssl/` | 75 development headers. |
| `usr/ssl/openssl.cnf`, `usr/ssl/misc/` | Configuration and helper scripts (`CA.pl`, `CA.sh`, `c_hash`, `c_info`, `c_issuer`, `c_name`, `tsget`). |
| `usr/ssl/certs/ca-certificates.crt` | Up-to-date CA certificate bundle, so HTTPS works. `/etc/profile` points `SSL_CERT_FILE` at it. |
| `usr/lib/pkgconfig/openssl.pc`, `libssl.pc`, `libcrypto.pc` | pkg-config files. |

### curl 7.36.0

* `usr/bin/curl` and `usr/bin/curl-config`.
* `usr/lib/libcurl.*` (`.so.4.3.0`, `.a`, `.la`), `usr/include/curl/` (9 headers), `usr/lib/pkgconfig/libcurl.pc` and `usr/share/aclocal/libcurl.m4`.
* Built with OpenSSL, so it supports HTTPS.

### wget 1.15

* `usr/bin/wget`, its configuration in `usr/etc/wgetrc`, and the manual in `usr/share/info/wget.info*`.

### Web browsers

| File | What it is |
|---|---|
| `usr/bin/links`, `usr/bin/links2.18` | Links, a text-mode browser for the console. |
| `usr/bin/links2.3.x11` | Links in graphics mode, for X11. |
| `usr/bin/dillo` | Dillo 0.8.0, a lightweight graphical browser (GTK+ 1.2). |
| `usr/bin/dpid`, `usr/bin/dpidc`, `usr/lib/dillo/dpi/` | Dillo's plugin daemon and its plugins: `bookmarks`, `downloads`, `ftp`, `hello` and `https`. |
| `usr/etc/dillorc`, `usr/etc/dpidrc` | Dillo configuration. |

### Other network tools

* `usr/bin/traceroute`.

## 4. Development: languages, libraries and headers

### Python 2.2

* `usr/bin/python`, `usr/bin/python2.2` and `usr/bin/pydoc`.
* `usr/lib/python2.2/`: the standard library (`.py`, `.pyc` and `.pyo`), 45 compiled extension modules in `lib-dynload/`, and `config/` for building extensions.
* `usr/include/python2.2/`: 70 headers.

### Lua 5.0.3

* `usr/bin/lua` (interpreter) and `usr/bin/luac` (compiler).
* `usr/lib/liblua.a`, `usr/lib/liblualib.a`, and the headers `usr/include/lua.h`, `lualib.h` and `lauxlib.h`.

### SQLite 2

* `usr/bin/sqlite`, `usr/lib/libsqlite.*` (`.so.0.0.0`, `.a`, `.la`) and `usr/include/sqlite.h`.

### flex and libtool

* flex: `usr/bin/flex`, `usr/bin/flex++` (a link to flex), `usr/lib/libfl.a` and `usr/include/FlexLexer.h`.
* libtool: `usr/bin/libtool`, `usr/bin/libtoolize`, `usr/share/libtool/` (`config.guess`, `config.sub`, `ltconfig`, `ltmain.sh`), `usr/share/aclocal/libtool.m4` and the manual in `usr/info/libtool.info*` and `usr/share/info/libtool.info*`.

### GLib and GTK+ 1.2.10

* Libraries in `usr/lib/`: `libglib`, `libgmodule`, `libgthread`, `libgdk` and `libgtk` (shared `-1.2.so.0`, static `.a` and `.la`).
* Headers in `usr/include/glib-1.2/`, `usr/include/gtk-1.2/` (120 files) and `usr/lib/glib/include/glibconfig.h`.
* `usr/bin/glib-config`, `usr/bin/gtk-config`, pkg-config files (`glib.pc`, `gmodule.pc`, `gthread.pc`, `gdk.pc`, `gtk+.pc`), and `usr/share/aclocal/glib.m4` and `gtk.m4`.
* `usr/etc/gtk/`: 51 locale-specific `gtkrc` files. `usr/share/themes/Default/gtk/gtkrc`: the default theme.
* Manuals: `usr/info/glib.info`, `gdk.info` and `gtk.info*`.

### LessTif (Motif clone)

* `usr/X11R6/LessTif/`: Motif 1.2, 2.0 and 2.1 compatible trees, with documentation in `doc/` (HTML and text).
* `usr/X11R6/lib/libXm.*`, `libMrm.*` and `libUil.*` (`.so.2.0.0`), and the header links `usr/X11R6/include/Xm`, `Mrm` and `uil`.
* `usr/X11R6/bin/mwm` (the Motif window manager), `uil` and `xmbind` (links into LessTif), plus `mxmkmf`.
* `usr/share/aclocal/ac_find_motif.m4`.

### Image libraries

| Library | Files |
|---|---|
| libjpeg 6b | `usr/lib/libjpeg.*` (`.so.62.0.0`, `.a`, `.la`), the headers `jpeglib.h`, `jconfig.h`, `jerror.h` and `jmorecfg.h`, and the tools `cjpeg`, `djpeg`, `jpegtran`, `rdjpgcom` and `wrjpgcom`. |
| libpng 1.0.10 | `usr/lib/libpng.so.2.1.0.10`, `usr/lib/libpng.a`, `usr/lib/libpng.so`, and the headers `png.h` and `pngconf.h`. |
| libXpm | `usr/X11R6/lib/libXpm.a`, `usr/X11R6/include/X11/xpm.h`, and the tools `usr/X11R6/bin/cxpm` and `sxpm`. |
| Hermes | `usr/lib/libHermes.*` (`.so.1.0.0`, `.a`, `.la`) and `usr/include/Hermes/` (9 headers). |

### SDL libraries

* **SDL_image** (new): `usr/lib/libSDL_image*` (`-1.2.so.0.0.0`, `.a`, `.la`), `usr/include/SDL/SDL_image.h`, and the test viewer `usr/bin/showimage`.
* **SDL_mixer** (rebuilt): `usr/lib/libSDL_mixer*`, now 962 KB instead of 224 KB. The libtool file no longer depends on smpeg. The players `usr/bin/playmus` and `playwave` were rebuilt too.
* **SDL_net** (rebuilt): `usr/lib/libSDL_net*`, now 140 KB instead of 12 KB.

### gpm 1.19.0 (mouse server)

* `usr/sbin/gpm`, `usr/bin/gpm-root` and `usr/bin/mev` (rebuilt).
* `usr/bin/hltest`, `usr/bin/disable-paste` and `usr/bin/mouse-test` (new).
* `usr/lib/libgpm.so.1.19.0` and `libgpm.a`, `usr/include/gpm.h`, and the manual `usr/info/gpm.info`.

### Other headers and libraries

* `usr/include/asm/asm-generic/pgtable.h` and `xor.h`.
* `usr/lib/libsupp.a` and `usr/include/clif.h`.
* `usr/X11R6/include/qpoint.h`.

## 5. Console applications

| Program | What it is |
|---|---|
| `usr/bin/mc`, `mcedit`, `mcview`, `mcmfmt` | Midnight Commander 4.6.1: file manager, editor and viewer. Support files in `usr/share/mc/` (syntax highlighting, extfs, menus, help and hints in several languages) and `usr/lib/mc/cons.saver`. |
| `usr/bin/sc`, `psc`, `scqref`, `usr/lib/sc/tutorial.sc` | sc, a spreadsheet for the terminal, with its tutorial. |
| `usr/bin/add` | Adding machine for the terminal (curses). |
| `usr/bin/pdftotext`, `pdftops`, `pdftopbm`, `pdfinfo`, `pdfimages`, `pdffonts` | PDF tools from xpdf. |
| `usr/bin/uniconv`, `uniprint`, `mytool` | Unicode tools from Yudit: converter, printer and keymap tool. |
| `usr/bin/xfinans` | (listed) |
| `usr/X11R6/bin/uufilter` | (listed) |

## 6. X11 applications

| Program | What it is |
|---|---|
| `usr/bin/AbiWord`, `usr/lib/abiword/` | AbiWord word processor, with its clipart, dictionary, fonts and icons. |
| `usr/bin/nedit`, `nedit_nc`, `usr/share/doc/nedit/` | NEdit text editor and its client. |
| `usr/bin/xpdf`, `usr/etc/xpdfrc` | xpdf PDF viewer. |
| `usr/bin/yudit`, `usr/share/yudit/` | Yudit 2.4, a Unicode text editor, with keymaps, fonts and translations. |
| `usr/X11R6/bin/siag`, `pw`, `egon`, `usr/X11R6/lib/siag/` | Siag Office: the Siag spreadsheet, the Pathetic Writer word processor and the Egon animator. |
| `usr/X11R6/bin/xspread`, `pxspread` | X11 versions of the sc spreadsheet. |
| `usr/X11R6/bin/xcircuit`, `usr/X11R6/lib/xcircuit-3.1/` | XCircuit 3.1, a circuit diagram editor. |
| `usr/X11R6/bin/xplanet`, `xplanetbg`, `tkxplanet`, `tzcoord.pl`, `usr/X11R6/share/xplanet/` | Xplanet, renders the Earth and planets as a window or desktop background. |
| `usr/bin/xearth`, `usr/X11R6/bin/xearth` | Xearth, a picture of the Earth as the root window. |
| `usr/X11R6/bin/xanim`, `usr/X11R6/README.xanim` | XAnim animation and video player. |
| `usr/X11R6/bin/xloadimage` | Image viewer. |
| `usr/X11R6/bin/xeyes` | The classic X eyes. |
| `usr/X11R6/bin/xmtoolbar`, `usr/X11R6/share/xmtoolbar/` | Toolbar for launching programs. The launcher script, by Scrivani DC, copies a default `.toolbar` to `/root` on first run. |
| `usr/bin/4p` | UberPaint 4p 0.10, a paint program (SDL). |
| `usr/share/mmaker/` | MenuMaker, generates menus for window managers. |
| `usr/X11R6/bin/imake` | imake, the X11 build tool. |
| `usr/X11R6/bin/xenon` | (listed) |
| `usr/X11R6/bin/xredit` | (listed) |
| `usr/bin/zic2xpm` | (listed) |

## 7. Games and emulators

Unless noted, the games are in `usr/games/`.

### Games

| Game | What it is |
|---|---|
| `3dpong`, `3dpong-handball.sh`, `3dpong-vs-computer.sh` | 3D Pong by Bill Kendrick, with launchers for handball and against the computer. |
| `icbm3d` | ICBM3D 0.4, a 3D Missile Command. |
| `missile`, `usr/share/missile/`, `usr/share/pixmaps/missile_icon_*.png` | A Missile Command game (SDL), with its graphics and icons. |
| `bobobot.x11` | Bobobot, by New Breed Software. |
| `brickout.x11`, `.brickout/` | Brickout, a Breakout game, with images, music and sounds. |
| `bugsquish`, `usr/share/bugsquish/` | Bug Squish 0.0.6 (SDL), with images, music and sounds. |
| `sdlzombies`, `usr/share/games/sdlzombies/` | SDL Zombies, with its data. |
| `xbomber`, `.xbomber/` | XBomber, with its levels, graphics and sounds, and a launcher script. |
| `xbomb` | XBomb 2.1, a minesweeper. |
| `XNetMine` | XNetMine, a minesweeper (© 1994 Martin Bauer). |
| `xinvaders`, `xinv3d` | Space Invaders for X11, and its 3D version. |
| `xtrojka` | xtrojka 1.1, a falling-blocks game. |
| `xtruco` | Truco, the card game. |
| `xmemory` | Memory card game. |
| `darkwell` | Darkwell 1.0.0. |
| `bingo` | Bingo. |
| `ztrack` | (listed) |
| `vitetris-051`, `vitetris-057`, `vitetris-059` | vitetris, Tetris for the terminal, in versions 0.51, 0.57 and 0.59.1. |
| `tetris.sh` | Tetris written in bash. |
| `gnuchess` | GNU Chess 5.04. |
| `xboard`, `usr/bin/pxboard`, `usr/share/info/xboard.info` | XBoard 4.2, the chess board for X11. |
| `xboard-vs-computer.sh`, `xboard-all-you.sh`, `xboard-online.sh` | Launchers by Scrivani DC: play against GNU Chess, play both sides, or play online at freechess.org (guest login works). |
| `usr/bin/moon-buggy`, `usr/bin/maint-buggy` | Moon Buggy 0.5.1, a terminal game, with its maintenance script and manual. |
| `usr/bin/xbill`, `usr/share/xbill/`, `usr/var/xbill/scores` | XBill, with its graphics and high-score file. |
| `usr/bin/xpenguins`, `usr/share/xpenguins/themes/` | XPenguins 2.2, penguins walking on the desktop. Themes: Big Penguins, Bill, Classic Penguins, Penguins and Turtles. |
| `README/` | Notes for xinvaders3d, xtrojka and gnuboy (including gnuboy configuration samples). |

### Emulators

The emulators look for ROMs in `usr/games/darnes_roms/`, `gnuboy_roms/` and `v2600_roms/`. ROM images are not part of this repository: bring your own.

| Emulator | What it is |
|---|---|
| `gnuboy.fb`, `gnuboy.x11` | gnuboy, a Game Boy and Game Boy Color emulator, for the framebuffer and for X11. |
| `darcnes` | DarcNES, an emulator for NES and other systems (`--system=`). |
| `v2600` | Virtual 2600 0.82, an Atari 2600 emulator. |
| `joy2key` | Turns joystick input into key presses, so keyboard games can be played with the Dreamcast controller. |

## 8. MAME

* `usr/lib/xmame/xmamerc`: the ROM path now also includes `/var/lib/xmame/MORE`.
* `var/lib/xmame/`: ROM directory, with a `MORE/` subfolder for extra sets. ROM images are not part of this repository: bring your own.
* `var/lib/xmame/xmame_commands`: Scrivani DC's quick reference: aliases (`MAME`, `LS`, `LSM`, `fb`), launch examples, `-listgames` and `-verifyroms` usage, and the `-x11mode` values.
* `var/lib/xmame/xmame_listgames`: the full `-listgames` output.

## 9. Scrivani DC's own programs (`/usr/scrv`)

Source code written by Scrivani DC and built on the Dreamcast. The C++ menu and some messages are in Portuguese.

### C (`usr/scrv/c/`)

| File | What it is |
|---|---|
| `hello.c` | Hello world. |
| `calc.c` | Calculator. |
| `clock.c` | Clock. |
| `cpu.c` | CPU monitor. |
| `guess.c` | Number guessing game. |
| `http.c` | Simple HTTP client over sockets. |
| `http_chat.c` | Chat over HTTP. |
| `weather.c` | Weather for any city: finds the place with OpenStreetMap Nominatim, then gets the current weather from Open-Meteo. |
| `pong.c` | Pong in the terminal. |
| `pongf.c` | Pong drawn straight to the framebuffer (`/dev/fb0`). |
| `snake.c` | Snake. |

### C++ (`usr/scrv/cpp/`)

| File | What it is |
|---|---|
| `src/menu_scrivani_cpp.sh` | Menu that launches all the programs below ("Menu de Aplicacoes - Scrivani Builds"). |
| `Makefile`, `src/build.sh` | Build every program into `/root` with `make` or with bash, and install the menu. |
| `src/adivinhe.cpp`, `src/adivinhe_new.cpp`, `adivinhe/` | "Adivinhe Rapido LinuxDC": a fast number-guessing game with an **online global leaderboard**. It detects the player's country, submits each score, and shows the ranking with `ranking_global.sh` (fetched with `carl`). Portuguese and English. |
| `src/conversor.cpp` | Unit converter. |
| `src/viewer.cpp` | File viewer. |
| `src/editor.cpp` | Text editor. |
| `src/clock.cpp` | Digital clock. |
| `src/cpu.cpp` | CPU monitor. |
| `src/dcgrep.cpp` | Word search in files. |
| `src/senha.cpp` | Password generator. |
| `src/calc.cpp` | Calculator. |
| `src/hello.cpp` | Hello world. |
| `src/shell.cpp` | A small shell. |
| `snake_with_joystick_poc/` | Proof of concept: Snake on the framebuffer controlled with the Dreamcast joystick (separate modules for framebuffer, input, snake, food and game loop, with its own Makefile). |

### Python (`usr/scrv/py/`)

* `scrivani.py`: hello world in Python 2.2.

## 10. Documentation, manuals and translations

* Manual pages in `usr/man/man1`, `man5`, `man6`, `man7` and `man8`, and in `usr/share/man/man1` and `man3` (library APIs such as OpenSSL and curl).
* Midnight Commander manual translations in `usr/man/es`, `hu`, `it`, `pl`, `ru` and `sr`.
* Info manuals for the new packages, in `usr/info/` and `usr/share/info/`.
* Message translations in `usr/share/locale/` for more than 40 languages, including `pt_BR`.
* X11 data in `usr/X11R6/lib/X11/` and `usr/X11R6/lib/app-defaults/`, and documentation in `usr/X11R6/doc/` and `usr/X11R6/man/`.

## 11. Original files changed

| File | Change |
|---|---|
| `etc/profile` | Exports `SSL_CERT_FILE=/usr/ssl/certs/ca-certificates.crt`, so the SSL tools find the CA bundle. |
| `etc/network/interfaces` | DHCP hostname changed from `sadie` to `dreamcast`. |
| `etc/localtime` | Default time zone changed from Asia/Tokyo to America/New_York. Use `saopaulo` or `tokyo` to switch. |
| `etc/ld.so.cache` | Regenerated for the new libraries. |
| `usr/lib/xmame/xmamerc` | ROM path adds `/var/lib/xmame/MORE`. |
| `usr/bin/smpeg-config` | Points to `/usr/bin/sdl-config` instead of the cross-compiler path `/usr/sh3-linux/bin/sdl-config`, so it works on the Dreamcast. |
| `usr/lib/libSDL_mixer.*`, `usr/lib/libSDL_net.*`, `usr/bin/playmus`, `usr/bin/playwave` | Rebuilt natively (see section 4). |
| `usr/sbin/gpm`, `usr/bin/gpm-root`, `usr/bin/mev`, `usr/lib/libgpm.so.1` | Rebuilt as gpm 1.19.0. |
| `usr/lib/libpng.so.2` | Link now points to the native build `libpng.so.2.1.0.10`. |
| `usr/info/dir` | Info directory index updated. |
| `boot/vmlinux` | File mode only; the kernel is unchanged. |
