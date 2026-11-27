# Notatnik

A laptop with one program on it: a calm, full-screen text window for writing.
No menus, no account, no browser, no notifications. Write in Polish, press
Ctrl+S, and the text saves itself under a name made from your first words.

Notatnik is a single C program with no dependencies beyond libc. It runs in any
terminal, in Code::Blocks, on a ThinkPad, or straight off the bootable ISO in the
releases page.

```
+------------------------------------------------------------------+
| NOTATNIK  18:43                                87% . 3h 12m left |
| Mój pierwszy list                      0001-moj-pierwszy.txt .   |
|                                                                  |
| Kiedy wracam do domu, siadam przy oknie i patrzę na podwórko.    |
| Jeszcze chwilę zostaję w ciszy. Potem robię herbatę.             |
|                                                                  |
|                                                                  |
| Ctrl+S zapisz . Esc lista . Ctrl+N nowy . F1 pomoc     34 słowa  |
+------------------------------------------------------------------+
```

## Writing

Start it and type. That is the whole program.

- **Ctrl+S** saves. The first time, the file name comes from the first five
  words of the text: `Mój list do mamy` becomes `moj-list-do-mamy.txt`
  (Polish letters are folded to plain ASCII; a number is added if the name is
  taken).
- **Esc** saves and shows the list of your texts.
- **Ctrl+N** starts a new text, **Ctrl+O** opens the list, **Ctrl+Q** saves and quits.
- **Ctrl+K** opens the command bar: `nowy`, `otworz 2`, `zapisz`,
  `nazwij inna-nazwa`, `motyw noc`, `bateria`, `aktualizacja`, `pomoc`, `wyjdz`.
- **F1** shows the help screen.

Everything is kept in plain `.txt` files inside `lessons/`, next to the program,
so any other computer can open them too. A new text is never created empty:
with nothing typed there is nothing to save.

### Polish

Typing works the way your terminal or laptop does it:

- in a normal terminal or desktop, just use the Polish keyboard layout;
- on the live ISO, the console loads the Polish layout and a Latin-2 font at
  boot, so **AltGr + a/c/e/l/n/o/s/x/z** gives **ą ć ę ł ń ó ś ź ż**
  (AltGr + Shift for capitals);
- the editor moves, deletes and wraps by whole letters, so a Polish letter is
  never cut in half.

## Build

Needs a C compiler and `make`:

```sh
make            # builds ./notatnik
make run        # builds and starts it
```

Run it from the folder that contains `lessons/`, because texts are found
relative to the working directory.

Code::Blocks users can open `notatnik.cbp` (Debug and Release targets, GCC,
working directory `.`).

## Keys

| Key | What it does |
| --- | --- |
| Ctrl+S | save |
| Esc | save and show the list of texts |
| Ctrl+N | new text |
| Ctrl+O | list of texts |
| Ctrl+K | command bar |
| Ctrl+Q | save and quit |
| F1 | help |
| arrows, Home, End, PgUp, PgDn | move the cursor |
| Delete, Backspace | delete a letter |
| mouse wheel | scroll the page or the list |
| click | open a text from the list |

In the list: `↑ ↓` choose, `Enter` opens, `N` starts a new text, `Esc` goes back
to writing, `Q` quits.

## Laptop and ThinkPad support

`notatnik --status` prints what the machine reports, and the top bar always
shows the battery. This is read straight from the kernel, so it works on a bare
console with no desktop environment:

- every battery pack is read and merged, so dual battery ThinkPads (T440, T460,
  X240-X270, T480 and friends) show one honest percentage and one honest time
- charge state and AC adapter state, with time left or time to full
- ThinkPad ACPI extras: fan speed and level from `/proc/acpi/ibm/fan`,
  temperatures from the thermal zones or `/proc/acpi/ibm/thermal`
- charge thresholds (`start 40% stop 80%`) when the firmware exposes them
- screen backlight level, and `bright +` / `bright -` in the command bar when
  `/sys/class/backlight` is writable
- the machine model, so the status line says `LENOVO ThinkPad X230`

On battery the screen refresh slows down to once a second to save power.

Two environment variables help when testing or when the hardware is odd:

```sh
NOTATNIK_BATTERY=82          # pretend the battery is at 82%
NOTATNIK_BATTERY=82,charging # pretend it is charging
NOTATNIK_SYSROOT=/tmp/fake   # read /sys and /proc from another root
```

## Updates

```sh
notatnik --update
```

asks GitHub for the newest release of `NOTATNIK_REPO` (set in `src/version.h`,
override with `NOTATNIK_REPO=owner/name`) and compares it with the version
this binary was built from. It only reads the public releases API: no account,
no upload, no telemetry.

## Live ISO

`make iso` builds `build/notatnik-<version>-amd64.iso`, a bootable image with
Notatnik as the only thing on it. Boot it from a USB stick or a virtual
machine: it starts in text mode, runs the writing program, and powers off when
you quit.

- boots with legacy BIOS/CSM boot, which every ThinkPad offers under
  BIOS setup, Startup, `UEFI/Legacy Boot: Both` (or Legacy First). UEFI-only
  boot is not supported by this image
- Polish keyboard layout and a Latin-2 console font are loaded before the
  program starts, so AltGr + letter writes ą ć ę ł ń ó ś ź ż
- battery, AC, ThinkPad ACPI, USB storage, FAT and ext4 are loaded at boot
- the image is silent: no audio module, no sound card driver, and the PC
  speaker and console bell are blocked, so the machine never beeps or plays
  anything
- label a USB stick `NOTATNIK` and your texts are saved on it between boots;
  without one the session lives in memory and disappears at power off

The ISO build downloads a pinned Debian kernel, Alpine busybox, syslinux and the
console tools once into `build/cache`, then needs `python3` with `pycdlib`:

```sh
pip install pycdlib
make iso
```

`tools/verify-iso.py` checks the result without booting: ISO9660 layout, the
El Torito boot entry, the isolinux boot info table checksum, and the kernel and
initramfs contents.

## Texts folder

```
lessons/
  witaj.txt          <- the welcome text that ships with the program
  moj-list-do-mamy.txt
  notatka-o-psie.txt
```

Every `.txt` file is one text. Add files there with any editor and they appear
in the list; nothing else is needed. `Esc` reloads the list.

## Files

```
src/main.c      writing screen, list of texts, editor, auto naming, commands
src/term.c      raw terminal, cell renderer, key and mouse parsing
src/util.c      UTF-8, wrapping, files, paths
src/laptop.c    battery, AC, thermal, fan, backlight, ThinkPad extras
src/update.c    GitHub release check
tools/          live ISO builder and its helpers
lessons/        where the writer's texts live
```

## License

MIT, see `LICENSE`.
