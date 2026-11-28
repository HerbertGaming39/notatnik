# Notatnik

Laptop szkolny dla ucznia z dysleksją: **KDE Plasma bez dźwięku, bez snapów,
bez gier**, z cichym wentylatorem i jednym programem do pisania notatek, który
zapisuje je sam w folderach przedmiotów.

To nie jest własny system złożony od zera. To zestaw, który zamienia **oficjalny
Debian 13** (albo Kubuntu 26.04 LTS) w taki laptop jedną komendą. Poprzednia
wersja projektu była własnym obrazem ISO i nie uruchamiała się na sprzęcie
ucznia — oficjalny obraz uruchamia się wszędzie (UEFI i BIOS), a instalator
tylko go dostraja.

Debian jest domyślnym wyborem, bo jego instalator waży **795 MB** i mieści się
w limicie GitHuba (poniżej 2 GiB na plik w wydaniu), a snapów nie ma tam wcale.
Kubuntu też działa: instalator sam rozpoznaje dystrybucję i wybiera właściwy
meta-pakiet pulpitu.

```
sudo bash install.sh
```

## Co to daje

| Wymaganie | Jak jest zrobione |
| --- | --- |
| KDE Plasma | Debian 13 „trixie" (Plasma 6.3, wsparcie do 2030) albo Kubuntu 26.04 LTS (Plasma 6.6, do 2029) |
| Bez dźwięku | karta dźwiękowa się nie ładuje, brak PipeWire/PulseAudio, cisza w konsoli |
| Bez snapów | w Debianie snapów nie ma wcale; na Kubuntu `snapd` usunięty, `/snap` wyczyszczony, powrót zablokowany w apt |
| Zero bloatu | zostają pulpit, Dolphin, Kate, Notatnik, Okular i Gwenview (PDF-y, zdjęcia, druk); gry, poczta, kontakty, media i LibreOffice precz |
| Bez gier | Steam, Lutris, Wine i paczki gier zablokowane w apt, Discover i dla ręcznych `.deb` |
| Jeden edytor | **Kate**; KWrite to ten sam silnik, więc jest usunięty |
| Drukuje | CUPS + panel Drukarki; druk z Kate, Okulara i Gwenview, także do pliku PDF |
| Zrzuty ekranu | PrintScreen → Spectacle, `Shift+Print` cały pulpit, `Meta+Shift+Print` fragment |
| Pliki z telefonu | **LocalSend** — notatka, zdjęcie i PDF lecą po WiFi, bez kabla, konta i chmury |
| Notatki same się zapisują | aplikacja Notatnik: `~/Notatki/<Przedmiot>/RRRR-MM-DD.txt` |
| Dla dysleksji | duża czcionka, luźne linie, ciepłe tło, Atkinson Hyperlegible gdy jest |
| Cichy wentylator | TLP `powersave`, bez turbo, thermald, bez indeksowania plików |
| WiFi | NetworkManager, oszczędzanie energii bez rozłączania |

W menu jest tylko to, co potrzebne do nauki: pulpit Plasma, **Dolphin**
(pliki), **Kate**, **Notatnik**, a do materiałów od nauczyciela **Okular**
(PDF-y i druk) i **Gwenview** (zdjęcia). Do tego Ustawienia systemu z panelem
Drukarki, Discover (tylko aktualizacje), Spectacle (PrintScreen) i **LocalSend**
(pliki z telefonu). Nie ma nic więcej: żadnej poczty, kontaktów ani kalendarza KDE
(Kontact, KMail, KOrganizer, Akonadi), żadnego odtwarzacza (Elisa, JuK, Dragon
Player, VLC), gier, archiwów (Ark), lupy ekranowej, przeglądarki ani pakietu
Office.
Pliki obsługuje Dolphin, nie GNOME Files — Nautilus ciągnąłby za sobą cały
stos GTK i GNOME, czyli dokładnie ten balast, którego nie chcemy.

## Instalacja

Potrzebujesz laptopa x86_64 (8 GB RAM wystarczy) i pendrive'a 2 GB (Debian)
albo 8 GB (Kubuntu).

### Debian 13 — zalecane, ISO 795 MB

1. **Pobierz instalator sieciowy** (794 820 608 bajtów):
   <https://cdimage.debian.org/debian-cd/current/amd64/iso-cd/debian-13.8.0-amd64-netinst.iso>
   (SHA-256: `3770c7a54890f7574a68a8b402e553806a81d6bccfb379554caad3a9a857931e`).
   Nagraj go na pendrive (`dd`, Rufus albo balenaEtcher) i uruchom laptopa z niego.
2. W kroku **„Wybór oprogramowania"** odznacz „Debian desktop environment"
   i „GNOME", a zaznacz **KDE Plasma**. Instalator dociągnie pakiety z sieci
   (około 2 GB), więc w tym momencie laptop potrzebuje WiFi albo kabla.
   Reszta instalacji jest zwykła: język polski, klawiatura, dysk, konto.
3. Po instalacji przejdź do sekcji **W obu systemach** niżej.

### Kubuntu 26.04 LTS — alternatywa

1. **Zainstaluj Kubuntu** z oficjalnego obrazu:
   <https://cdimage.ubuntu.com/kubuntu/releases/26.04.1/release/kubuntu-26.04.1-desktop-amd64.iso>
   (SHA-256: `831e4d4bb85098339ba43d3502cd6619b27e76daf37246a084cd68a6413090b8`).
   Instalator sam poprosi o język polski, klawiaturę i WiFi — niczego nie
   trzeba podmieniać w obrazie.

### W obu systemach

1. Po pierwszym zalogowaniu otwórz terminal (Konsole) i wpisz:

   ```sh
   sudo apt update
   git clone https://github.com/HerbertGaming39/notatnik
   cd notatnik
   sudo bash install.sh --dry-run   # najpierw zobacz plan
   sudo bash install.sh
   ```

   Bez `git`: pobierz repozytorium jako ZIP z GitHuba, rozpakuj i uruchom
   `sudo bash install.sh` w tym folderze.
2. Wyloguj się i zaloguj ponownie (albo zrestartuj). Notatnik wstanie sam.

Instalacja trwa kilka minut i wymaga internetu (apt dociąga Kate, TLP i Qt).
`--dry-run` nic nie zmienia, tylko pokazuje, co by zrobił.

### Opcje

```sh
sudo bash install.sh                 # pełna instalacja
sudo bash install.sh --apps-only     # tylko aplikacja Notatnik
sudo bash install.sh --keep-office   # zostaw LibreOffice
sudo bash install.sh --no-quiet-fan  # nie ruszaj zasilania i wentylatora
sudo bash install.sh --in-chroot     # do przygotowania obrazu (bez konta i usług)
```

## Notatki

Program otwiera się maksymalnie, z listą przedmiotów po lewej i miejscem do
pisania po prawej. Nie ma menu, konta ani chmury.

- **Przedmiot = folder.** `Matematyka`, `Historia`, `Polski` — dodajesz
  przyciskiem `+ Przedmiot`.
- **Dzień = plik.** Każdy dzień to `~/Notatki/Matematyka/2026-11-28.txt`.
  Strzałkami `◀ ▶` przy dacie cofasz się do wcześniejszych dni.
- **Zapisuje się sam** po 4 sekundach przerwy w pisaniu, przy zmianie
  przedmiotu, przy zmianie dnia i przy zamykaniu. Zapis jest atomowy, więc
  prąd może zniknąć w dowolnym momencie i plik zostanie cały.
- **Kopie.** Poprzednia wersja trafia do `~/Notatki/.kopie/<Przedmiot>/`
  (ostatnie 20 na plik). Nic nie ginie po skasowaniu tekstu.
- **Nowa notatka** (`Ctrl+N`) wstawia godzinę, żeby notatki z jednego dnia się
  nie zlewały.
- **`A-` / `A+`** zmieniają wielkość tekstu i to ustawienie zostaje na stałe.
- Polecenia: `Ctrl+S` zapisz teraz, `Ctrl+N` nowa notatka, `Ctrl+Q` wyjście.

Pliki to zwykły tekst UTF-8 — otworzysz je w Kate, na telefonie i na każdym
innym komputerze. Kopia zapasowa to skopiowanie folderu `~/Notatki`.

### Dysleksja

Domyślnie: 15 pt, interlinia 160%, lekko rozstrzelone litery, tło w kolorze
papieru (`#FCF8EC`), bez numerów linii i bez numerowania stron. Program sam
wybiera pierwszą dostępną czcionkę z listy: Atkinson Hyperlegible,
OpenDyslexic, Lexend, Verdana, DejaVu Sans. Doinstalowanie czcionki:

```sh
sudo apt install fonts-atkinson-hyperlegible
```

Instalator wyłącza też migające powiadomienia systemu o dźwięku (bo dźwięku
nie ma).

## Cichy wentylator

Hałas w tanich laptopach to prawie zawsze turbo i wysoka temperatura, nie sam
wentylator. Dlatego:

- TLP w trybie `powersave` (na baterii i na kablu), `CPU_BOOST=0`,
  profil platformy `low-power`,
- `intel_pstate/no_turbo=1` na Intelu (usługa `notatnik-cichy-wentylator`),
- `thermald` na Intelu,
- wyłączone indeksowanie plików Baloo (dysk i procesor nie pracują w tle).

Kompromis jest świadomy: laptop jest trochę wolniejszy, ale cichy i chłodny.
Jeśli wentylator nadal wyje, to sprawa sprzętu — kurz w radiatorze, wyschnięta
pasta, profil „Performance" w BIOS-ie albo tryb „Quiet" wyłączony. Żaden system
tego nie naprawi.

## Gry

Zablokowane na dwa sposoby:

1. `/etc/apt/preferences.d/50-notatnik-bez-gier` — apt i Discover (PackageKit)
   w ogóle nie widzą `steam`, `lutris`, `wine*`, `flatpak` i paczek gier.
2. `/etc/apt/apt.conf.d/99-notatnik-guard` — zapora `notatnik-guard` sprawdza
   każdą paczkę przed instalacją, więc ręcznie ściągnięty `.deb` też nie wejdzie.

Komunikat jest po polsku: „Gry są wyłączone na tym laptopie". Odblokowanie
(opiekun sprzętu):

```sh
sudo rm /etc/apt/preferences.d/50-notatnik-bez-gier \
        /etc/apt/apt.conf.d/99-notatnik-guard
sudo apt update
```

## PDF-y, zdjęcia, druk i zrzuty ekranu

- **PDF** otwiera Okular: czyta, przewija, powiększa i **drukuje** (także
dwustronnie, kilka stron na kartce i w skali).
- **Zdjęcia** otwiera Gwenview: podgląd, obrót, pokaz slajdów i wydruk.
- **Druk** to CUPS. Drukarkę podłączasz kablem USB albo przez WiFi:
  Ustawienia systemu → Drukarki → „Dodaj drukarkę" — system sam znajdzie
  urządzenie w sieci. Bez drukarki też się da: drukarka o nazwie **PDF**
  zapisuje dokument do pliku PDF w folderze domowym.
- **Notatkę** drukujesz z Kate przez `Ctrl+P`; Okular i Gwenview mają to samo
  w menu.
- **PrintScreen** to zrzut ekranu: klawisz otwiera Spectacle z wyborem trybu,
  `Shift+Print` robi od razu cały pulpit, `Meta+Shift+Print` pozwala zaznaczyć
  fragment. Zrzut zapisujesz przyciskiem „Zapisz" (domyślnie `~/Obrazy`).
  Skróty zmienisz w Ustawieniach systemu → Klawiatura → Skróty klawiszowe.

## Pliki z telefonu (LocalSend)

Uczeń nie potrzebuje kabla ani konta: w telefonie instaluje się darmowy
**LocalSend** (Google Play, F-Droid albo App Store), laptop ma go z tego zestawu.
Oba urządzenia w tej samej sieci WiFi → laptop widzi telefon i odwrotnie.
Wysyłasz zdjęcie z tablicy, PDF od nauczyciela albo notatkę z telefonu.
Nic nie idzie przez internet: pliki lecą bezpośrednio po WiFi, w obie strony.
Gdy WiFi w szkole blokuje urządzenia, włącz hotspot w telefonie i podłącz do
niego laptopa.

## Czego ten zestaw nie robi

- **Nie ma własnego ISO.** GitHub pozwala na plik do 2 GB w wydaniu, a obraz
  Kubuntu ma 4,7 GiB (5 072 990 208 bajtów), więc zamiast podmieniać obraz
  dajemy instalator, który działa na oficjalnym. Dzięki temu działa UEFI,
  Secure Boot i WiFi od razu.
- Nie szyfruje dysku, nie filtruje internetu i nie blokuje YouTube — to nie
  jest program do kontroli rodzicielskiej.
- Nie instaluje pakietu Office. Notatki to czysty tekst; `.docx` otworzysz po
  `sudo apt install libreoffice-writer`.
- Nie otwiera archiwów (zip, rar, 7z), bo nie ma Arka. Doinstaluj, gdy
  potrzebne: `sudo apt install ark` (blokada gier tego nie dotyczy).
- **ISO 2 GB: z Debianem tak, z Kubuntu nie.** Instalator Debiana waży 795 MB
  i mieści się w limicie GitHuba, ale pakiety pulpitu dociąga z sieci w trakcie
  instalacji. Obraz Kubuntu ma 5,07 GB i nie da się go „skompresować" — plik
  jest taki, jaki wydało Ubuntu. Własny obraz z Cubic zmieści się w 2 GB, ale to
  powrót do obrazów składanych ręcznie, a właśnie taki obraz nie chciał
  wystartować na laptopie ucznia.
- **ISO nie leży w repozytorium.** Git blokuje pliki powyżej 100 MiB, więc obrazu
  nie ma w repo — jest tylko link do oficjalnego serwera i suma SHA-256.
  Wrzucanie cudzego ISO do wydania na GitHubie też nie jest dobrym pomysłem:
  GitHub nie jest CDN-em i regulamin może to uznać za nadużycie.
- Nie dotyka firmware'u ani BIOS-u, więc nie naprawi zepsutego sprzętu.

## Co jest w środku

```
install.sh              wygodny start: sudo bash install.sh
provision/install.sh    instalator: opcje i kolejność kroków
provision/lib/          wspólne funkcje (apt, usługi, pliki, wykrywanie dystrybucji)
provision/steps/        10 snap, 20 dźwięk, 30 pulpit, 35 LocalSend,
                        40 gry, 50 wentylator, 60 aplikacja, 90 sprawdzenie
app/notatnik.py         aplikacja: zapis, foldery, okno Qt
app/*.desktop           wpis w menu i autostart
VERSION                 wersja zestawu
```

Każdy krok można uruchomić osobno:

```sh
sudo bash provision/steps/40-games.sh
```

Wszystko jest idempotentne — powtórne uruchomienie nic nie psuje.

## Testy

```sh
python3 app/notatnik.py --selftest        # logika zapisu, bez Qt
python3 app/notatnik.py --qt-selftest     # okno bez ekranu (wymaga PyQt6)
bash -n provision/steps/*.sh             # składnia skryptów
```

To samo robi GitHub Actions (`.github/workflows/check.yml`) po każdym commicie.

## Licencja

MIT, patrz `LICENSE`.
