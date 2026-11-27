# Changelog

## 2.1.0

- The program and the whole project are now called **Notatnik**; the old
  "Lesson OS" name is gone everywhere (window, ISO label, binary, folders and
  GitHub repository).
- The live image is silent: it carries no audio modules, loads no sound card
  driver, and the PC speaker and console bell are disabled at boot. Nothing in
  the program ever plays a sound.
- Texts, the `lessons/` folder and the auto-naming from the first words are
  unchanged. A stick labelled `NOTATNIK` saves your work between boots.

## 2.0.0

- Notatnik is now a writing program, not a reading tutorial: it opens on a
  blank page and you type straight away. The six lesson folders are gone.
- Texts save themselves into `lessons/`. The first save takes the file name
  from the first five words ("Mój list do mamy" -> `moj-list-do-mamy.txt`),
  folding Polish letters to ASCII and adding a number if the name is taken.
  `nazwij` renames a saved text.
- The saved texts list (`Esc`, `Ctrl+O`) shows the first line of each text,
  its word count and its date.
- Polish typing: the editor moves, deletes and wraps by whole UTF-8 letters,
  the interface is in Polish, and the live ISO loads the Polish console layout
  and a Latin-2 font so AltGr + letter writes ą ć ę ł ń ó ś ź ż.
- `F1` help, `Ctrl+K` command bar (`nowy`, `otworz`, `zapisz`, `nazwij`,
  `motyw`, `bateria`, `aktualizacja`, `wyjdz`).
- PDF and ZIP export were removed: the built-in PDF writer could not render
  Polish letters, and a text no longer lives in a lesson folder.
- Battery, ThinkPad, update check and live ISO support are unchanged.

## 1.1.0

- Full laptop support: every battery pack is merged, so dual battery ThinkPads
  report one percentage and one time; AC state, charge time, thermal zones,
  ThinkPad fan speed and charge thresholds are read from the kernel.
- `notatnik --status` and the `B` key show the machine, battery, AC,
  brightness, temperature and fan at a glance.
- `bright +` / `bright -` commands and a status bar that slows its refresh on
  battery to save power.
- Update check against GitHub releases: `notatnik --update`, the `U` key and
  the `update` command.
- Bootable live ISO (legacy/CSM boot) with ThinkPad ACPI and USB storage
  built in, and optional saving to a USB stick labelled `NOTATNIK`.
- The app renders correctly on the bare Linux console: 16 colour palette
  mapping and ASCII fallbacks for typographic punctuation.
- Help screen scrolls instead of running off small screens.
- `--version`, `--help`, `--status` and `--update` command line flags.

## 1.0.0

- Text only rewrite in C with no dependencies: terminal renderer, reading
  ruler, spacing, focus mode, themes, simple and advanced modes, built-in
  editor, PDF and ZIP export, six lessons.
- Code::Blocks project and plain `Makefile`.
