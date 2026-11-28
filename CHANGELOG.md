# Changelog

## 3.0.0

Notatnik przestaje byc wlasnym systemem z terminalowym edytorem i staje sie
zestawem na prawdziwej dystrybucji z KDE (Debian albo Kubuntu). Powod:
poprzednie ISO nie uruchamialo sie na sprzecie ucznia, a skladany od zera obraz
nie ma szans byc tak pewny jak oficjalny obraz dystrybucji.

- Baza: **Debian 13 „trixie" z KDE Plasma 6.3** (domyslnie) albo **Kubuntu
  26.04 LTS** (Plasma 6.6). Instalator rozpoznaje dystrybucje po
  `/etc/os-release` i wybiera meta-pakiet pulpitu: `kde-plasma-desktop` na
  Debianie, `kubuntu-desktop` na Kubuntu. Instalujesz normalny, oficjalny
  obraz (UEFI i BIOS), potem jedna komenda: `sudo ./install.sh`.
- Debian wygrywa rozmiarem: netinst to 795 MB (794 820 608 B), wiec miesci sie
  w limicie GitHuba (2 GiB na plik w wydaniu), a snapow nie ma tam wcale —
  krok `10-snap` tylko dopina przypinke apt. Kubuntu zostaje jako alternatywa.
- Dolphin i Konsole instaluja sie teraz jawnie, bo na Debianie minimalny pulpit
  nie zawsze je ciagnie; weryfikacja sprawdza takze terminal.
- Bez snapow: `snapd` usuniety, `/snap` wyczyszczony, powrot zablokowany
  przypinka apt (`Pin-Priority: -1`). Zostaje tylko apt.
- Cisza: karta dzwiekowa w ogole sie nie laduje (`blacklist snd*`, `install
  snd_hda_intel /bin/true`), usuniete PipeWire, WirePlumber, PulseAudio, ALSA
  utils, mikser KDE; wylaczony dzwonek konsoli. Nic nie ma jak zagrac dzwieku.
- KDE Plasma i **Kate** jako jedyny edytor (KWrite usuniety, bo to ten sam
  silnik). Usuniete gry, Kontact/Akonadi, torrent, odtwarzacze, edukacyjne
  zapchajdziury i LibreOffice (`--keep-office` zostawia).
- Zero bloatu, ciag dalszy: wylecialo cale KDE PIM (KMail, Kontact,
  KOrganizer, KAddressBook, KNotes, Kalendar, Akonadi), wszystkie odtwarzacze
  (Elisa, JuK, Dragon Player, Kamoso, K3b, VLC, mpv, Totem, Rhythmbox,
  Audacious, Kaffeine), KDE Connect, IRC, KGet, KRDC/KRFB, Skanlite,
  KGpg/Kleopatra, KHelpCenter, KWrite, menedzer portfela i ekran powitalny.
  Wylecialy tez archiwa (Ark) i lupa ekranowa `kmag`. W menu zostaje tylko
  to, co potrzebne do nauki: pulpit, Dolphin, Kate, Notatnik, Okular (PDF-y)
  i Gwenview (zdjecia).
- Materialy i druk: **Okular** czyta i drukuje PDF-y, **Gwenview** oglada
  i drukuje zdjecia, a **CUPS** z panelem Drukarki (Ustawienia systemu) obsluguje
  drukarki USB i sieciowe; `printer-driver-cups-pdf` daje drukarke "PDF", wiec
  notatke da sie zapisac do pliku bez zadnej drukarki.
- **PrintScreen dziala**: Spectacle jest podpiety pod KGlobalAccel (`Print`
  otwiera okno, `Shift+Print` caly pulpit, `Meta+Shift+Print` zaznaczenie).
  KHotkeys nie jest uzywane, bo Plasma 6 je usunela.
- **LocalSend**: nowy krok `35-localsend` instaluje oficjalny `.deb` z GitHuba
  (wersja i architektura wybierane automatycznie: x86-64 i arm-64), wiec
  zdjecia, PDF-y i notatki leca miedzy telefonem a laptopem po WiFi, bez kabla,
  konta i chmury. Pobranie jest opcjonalne: bez internetu instalator leci dalej.
- Usuwanie pakietow najpierw sprawdza (`apt-get -s purge`), czy nie zabierze
  czesci pulpitu KDE; jesli tak, pomija taki pakiet i mowi o tym glosno.
  Weryfikacja pilnuje teraz braku PIM, braku odtwarzaczy, braku lupy, tego, ze
  Kate jest jedynym edytorem, ze dziala Okular, Gwenview, CUPS, LocalSend
  i skrot PrintScreen.
- Gry zablokowane na dwoch poziomach: przypinka apt (apt i Discover nie widza
  Steama, Lutris, Wine ani paczek gier) oraz zapora `notatnik-guard` dla recznie
  sciagnietych `.deb`. Wyjscie awaryjne opisane w `/etc/notatnik/README`.
- Cichy laptop: TLP w trybie `powersave`, bez turbo (`no_turbo=1`, `CPU_BOOST=0`,
  profil `low-power`), thermald na Intelu, wylaczone indeksowanie plikow Baloo
  i oszczedzanie energii WiFi. Mniej ciepla to cichszy wentylator.
- Nowa aplikacja **Notatnik** (Python + Qt): przedmiot = folder, dzien = plik,
  autozapis po 4 sekundach bezczynnosci, zapis atomowy, kopie w
  `~/Notatki/.kopie` (ostatnie 20), duza czcionka, cieply papier, tryb
  cierpliwy dla dysleksji (Atkinson Hyperlegible, gdy jest w systemie),
  `A-`/`A+`, przelaczanie dni, `Ctrl+S`, `Ctrl+N`, `Ctrl+Q`.
- `provision/install.sh` dziala tez w `--in-chroot`, wiec ten sam kod moze
  przygotowac obraz i pozniejsza instalacje.
- CI sprawdza wykrywanie dystrybucji (Debian/Kubuntu) i robi `--dry-run`
  zarowno na Ubuntu, jak i z podstawionym `/etc/os-release` Debiana.
- Usuniety stary edytor terminalowy w C, jego ISO i projekt Code::Blocks.
  Wersja 2.1.0 zostaje w tagu `v2.1.0` i w starym wydaniu.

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
