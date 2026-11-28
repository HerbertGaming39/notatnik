#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Notatnik - notatki, ktore zapisuja sie same.

Program jest czescia zestawu "Notatnik" dla laptopa szkolnego:
jeden przedmiot = jeden folder, jeden dzien = jeden plik tekstowy,
zapis dzieje sie sam, bez Ctrl+S i bez chmury.

Warstwa bez Qt (Sciezki, Settings, Notebook, selftest) jest zwyklym
Pythonem, wiec dziala takze na komputerze bez zainstalowanego Qt.
"""

from __future__ import annotations

import argparse
import configparser
import datetime as _dt
import os
import sys
import tempfile
import time
from pathlib import Path

APP_NAME = "Notatnik"
APP_VERSION = "3.0.0"

DEFAULT_SUBJECT = "Inne"
BACKUP_DIR = ".kopie"
TMP_SUFFIX = ".tmp"

DEFAULT_SETTINGS = {
    "root": "~/Notatki",
    "autosave_seconds": "4",
    "font_family": "",
    "font_size": "15",
    "line_height": "160",
    "letter_spacing": "0.4",
    "background": "#FCF8EC",
    "foreground": "#1A1A1A",
    "backups": "20",
}

# Kolejnosc, w jakiej program szuka czcionki przyjaznej dysleksji.
FONT_CANDIDATES = (
    "Atkinson Hyperlegible",
    "OpenDyslexic",
    "Lexend",
    "Verdana",
    "DejaVu Sans",
)


# --------------------------------------------------------------------------
# Logika zapisu - bez Qt, zeby dalo sie ja sprawdzic testem.
# --------------------------------------------------------------------------

def valid_subject(name: str) -> str:
    """Zwraca poprawna nazwe folderu przedmiotu albo pusty napis."""
    name = (name or "").strip().strip("/")
    name = name.replace("/", "-").replace("\\", "-").replace("\0", "")
    name = " ".join(name.split())
    if not name or name.startswith("."):
        return ""
    return name[:60]


def atomic_write(path: Path, text: str) -> None:
    """Zapisuje plik tak, zeby nigdy nie zostal pusty ani polowiczny."""
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + TMP_SUFFIX)
    with open(tmp, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
        fh.flush()
        os.fsync(fh.fileno())
    os.replace(tmp, path)
    try:
        dir_fd = os.open(str(path.parent), os.O_RDONLY)
    except OSError:
        return
    try:
        os.fsync(dir_fd)
    except OSError:
        pass
    finally:
        os.close(dir_fd)


class Settings:
    """Ustawienia w ~/.config/notatnik/notatnik.conf."""

    def __init__(self, path: Path | str | None = None):
        self.path = Path(path) if path else (
            Path.home() / ".config" / "notatnik" / "notatnik.conf"
        )
        self.data = dict(DEFAULT_SETTINGS)
        self.load()

    def load(self) -> None:
        parser = configparser.ConfigParser()
        try:
            parser.read(self.path, encoding="utf-8")
        except (OSError, configparser.Error):
            return
        if parser.has_section("notatnik"):
            for key, value in parser.items("notatnik"):
                if key in self.data:
                    self.data[key] = value

    def save(self) -> None:
        parser = configparser.ConfigParser()
        parser["notatnik"] = self.data
        try:
            self.path.parent.mkdir(parents=True, exist_ok=True)
            tmp = self.path.with_name(self.path.name + TMP_SUFFIX)
            with open(tmp, "w", encoding="utf-8") as fh:
                fh.write("; Notatnik - ustawienia programu\n")
                parser.write(fh)
            os.replace(tmp, self.path)
        except OSError:
            pass

    def number(self, key: str, fallback: int) -> int:
        try:
            return int(float(self.data.get(key, fallback)))
        except (TypeError, ValueError):
            return fallback

    def decimal(self, key: str, fallback: float) -> float:
        try:
            return float(self.data.get(key, fallback))
        except (TypeError, ValueError):
            return fallback

    def text(self, key: str) -> str:
        return str(self.data.get(key, ""))

    @property
    def root(self) -> Path:
        raw = self.text("root") or "~/Notatki"
        return Path(os.path.expanduser(raw))


class Notebook:
    """Foldery przedmiotow i pliki dzienne.

    Notatki/<Przedmiot>/<RRRR-MM-DD>.txt

    Kazdy zapis jest atomowy, a poprzednia wersja trafia do
    Notatki/.kopie/<Przedmiot>/<RRRR-MM-DD>-<godzina>.bak (ostatnie 20).
    """

    def __init__(self, root: Path, subject: str = DEFAULT_SUBJECT,
                 day: _dt.date | None = None, settings: Settings | None = None):
        self.root = Path(root)
        self.settings = settings
        self.subject = valid_subject(subject) or DEFAULT_SUBJECT
        self.day = day or _dt.date.today()
        self.saved_at: _dt.datetime | None = None
        try:
            self.root.mkdir(parents=True, exist_ok=True)
            (self.root / DEFAULT_SUBJECT).mkdir(exist_ok=True)
            self.folder().mkdir(exist_ok=True)
        except OSError:
            pass

    # -- przedmioty --------------------------------------------------------
    def subjects(self) -> list[str]:
        found: list[str] = []
        try:
            for entry in self.root.iterdir():
                if not entry.is_dir() or entry.name.startswith("."):
                    continue
                found.append(entry.name)
        except OSError:
            return [DEFAULT_SUBJECT]
        found.sort(key=str.casefold)
        if DEFAULT_SUBJECT not in found:
            found.insert(0, DEFAULT_SUBJECT)
        return found

    def ensure_subject(self, name: str) -> str:
        clean = valid_subject(name)
        if not clean:
            return self.subject
        try:
            (self.root / clean).mkdir(parents=True, exist_ok=True)
        except OSError:
            return self.subject
        return clean

    # -- pliki -------------------------------------------------------------
    def folder(self) -> Path:
        return self.root / self.subject

    def path_for(self, subject: str | None = None,
                 day: _dt.date | None = None) -> Path:
        subject = subject or self.subject
        day = day or self.day
        return self.root / subject / f"{day.isoformat()}.txt"

    def load(self) -> str:
        try:
            return self.path_for().read_text(encoding="utf-8")
        except FileNotFoundError:
            return ""
        except (OSError, UnicodeDecodeError):
            return ""

    def save(self, text: str, force: bool = False) -> bool:
        """Zapisuje tekst. Zwraca True, jesli plik naprawde sie zmienil."""
        text = (text or "").replace("\r\n", "\n")
        target = self.path_for()
        try:
            old = target.read_text(encoding="utf-8")
        except FileNotFoundError:
            old = None
        except (OSError, UnicodeDecodeError):
            old = None
        if old == text and not force:
            return False
        if old is not None and old != text:
            self._backup(target, old)
        try:
            atomic_write(target, text)
        except OSError:
            return False
        self.saved_at = _dt.datetime.now()
        return True

    def _backup(self, target: Path, old: str) -> None:
        keep = 20
        if self.settings is not None:
            keep = max(1, self.settings.number("backups", 20))
        folder = self.root / BACKUP_DIR / self.subject
        stamp = _dt.datetime.now().strftime("%H%M%S")
        backup = folder / f"{self.day.isoformat()}-{stamp}.bak"
        try:
            atomic_write(backup, old)
            self._prune(folder, keep)
        except OSError:
            pass

    def _prune(self, folder: Path, keep: int) -> None:
        try:
            files = sorted(
                (p for p in folder.iterdir() if p.suffix == ".bak"),
                key=lambda p: p.name,
            )
        except OSError:
            return
        for stale in files[:-keep]:
            try:
                stale.unlink()
            except OSError:
                pass

    # -- pisanie -----------------------------------------------------------
    def new_note(self, text: str) -> str:
        """Dodaje naglowek z godzina, zeby notatki sie nie zlewaly."""
        stamp = _dt.datetime.now().strftime("%H:%M")
        body = (text or "").rstrip("\n")
        if body:
            return f"{body}\n\n[{stamp}]\n"
        return f"[{stamp}]\n"

    def shift_day(self, days: int) -> None:
        self.day = self.day + _dt.timedelta(days=days)

    def is_today(self) -> bool:
        return self.day == _dt.date.today()


# --------------------------------------------------------------------------
# Test logiki - uruchamiany przez "notatnik --selftest" i w CI.
# --------------------------------------------------------------------------

def selftest() -> int:
    done = 0

    def check(what: str, condition: bool) -> None:
        nonlocal done
        done += 1
        if not condition:
            raise SystemExit(f"SELFTEST FAIL: {what}")
        print(f"  ok  {what}")

    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        settings = Settings(base / "cfg" / "notatnik.conf")
        settings.data["root"] = str(base / "Notatki")
        settings.data["backups"] = "3"
        settings.save()

        again = Settings(base / "cfg" / "notatnik.conf")
        check("ustawienia zapisuja sie i czytaja",
              again.text("root") == str(base / "Notatki"))
        check("liczba w ustawieniach", again.number("backups", 0) == 3)

        nb = Notebook(settings.root, subject="Matematyka", settings=settings)
        check("folder przedmiotu powstaje", nb.folder().is_dir())
        check("pusty dzien to pusty tekst", nb.load() == "")

        first = "Kwas siarkowy i woda.\n"
        check("pierwszy zapis", nb.save(first) is True)
        target = nb.path_for()
        check("plik dzienny istnieje", target.is_file())
        check("tresc w pliku", target.read_text(encoding="utf-8") == first)
        check("brak plikow tymczasowych",
              not list(nb.folder().glob("*" + TMP_SUFFIX)))
        check("ten sam tekst nie zapisuje sie drugi raz",
              nb.save(first) is False)

        second = first + "Doswiadczenie 3: gaz.\n"
        check("zmiana zapisuje sie", nb.save(second) is True)
        backups = sorted((settings.root / BACKUP_DIR / "Matematyka").iterdir())
        check("poprzednia wersja jest w kopii", len(backups) == 1)
        check("kopia ma stara tresc",
              backups[0].read_text(encoding="utf-8") == first)

        for index in range(6):
            nb.save(second + f"krok {index}\n")
        backups = list((settings.root / BACKUP_DIR / "Matematyka").iterdir())
        check("kopii nie jest wiecej niz 3", len(backups) <= 3)

        check("naglowek nowej notatki ma godzine",
              nb.new_note("tekst").startswith("tekst\n\n["))
        check("nowa notatka w pustym pliku",
              nb.new_note("").startswith("["))

        nb.shift_day(-1)
        check("wczoraj to inny plik", not nb.is_today())
        check("wczorajszy plik ma inna nazwe",
              nb.path_for().name != target.name)

        check("nazwa przedmiotu bez ukosnikow",
              valid_subject("Matematyka/1 klasa") == "Matematyka-1 klasa")
        check("pusta nazwa odrzucona", valid_subject("   ") == "")
        check("ukryty folder odrzucony", valid_subject(".ukryty") == "")

        nb2 = Notebook(settings.root, subject="Fizyka", settings=settings)
        nb2.save("Predkosc to droga przez czas.\n")
        names = nb2.subjects()
        check("lista przedmiotow", "Fizyka" in names and "Matematyka" in names)
        check("foldery ukryte nie sa przedmiotami",
              not any(name.startswith(".") for name in names))

    print(f"SELFTEST OK ({done} sprawdzen)")
    return 0


# --------------------------------------------------------------------------
# Warstwa Qt - tylko tu, zeby logika wyzej dzialala bez Qt.
# --------------------------------------------------------------------------

QT_BINDING = ""

try:
    from PyQt6.QtCore import Qt, QTimer, QUrl
    from PyQt6.QtGui import (
        QColor, QDesktopServices, QFont, QFontDatabase, QKeySequence,
        QShortcut, QTextBlockFormat, QTextCursor,
    )
    from PyQt6.QtWidgets import (
        QApplication, QHBoxLayout, QInputDialog, QLabel, QListWidget,
        QListWidgetItem, QMessageBox, QPushButton, QSplitter, QTextEdit,
        QVBoxLayout, QWidget,
    )
    QT_BINDING = "PyQt6"
except ImportError:  # pragma: no cover - zalezy od systemu
    try:
        from PyQt5.QtCore import Qt, QTimer, QUrl
        from PyQt5.QtGui import (
            QColor, QDesktopServices, QFont, QFontDatabase, QKeySequence,
            QTextBlockFormat, QTextCursor,
        )
        from PyQt5.QtWidgets import (
            QApplication, QHBoxLayout, QInputDialog, QLabel, QListWidget,
            QListWidgetItem, QMessageBox, QPushButton, QShortcut, QSplitter,
            QTextEdit, QVBoxLayout, QWidget,
        )
        QT_BINDING = "PyQt5"
    except ImportError:
        QT_BINDING = ""


def _selection_document():
    if hasattr(QTextCursor, "SelectionType"):
        return QTextCursor.SelectionType.Document
    return QTextCursor.Document  # pragma: no cover - PyQt5


def _line_height_proportional():
    if hasattr(QTextBlockFormat, "LineHeightTypes"):
        return QTextBlockFormat.LineHeightTypes.ProportionalHeight
    return QTextBlockFormat.ProportionalHeight  # pragma: no cover - PyQt5


def pick_font_family(wanted: str) -> str:
    """Pierwsza dostepna czcionka z listy przyjaznych dysleksji."""
    try:
        families = set(QFontDatabase.families())
    except Exception:  # pragma: no cover - brak Qt
        return wanted or ""
    if wanted and wanted in families:
        return wanted
    for candidate in FONT_CANDIDATES:
        if candidate in families:
            return candidate
    return ""


# Bez Qt modul ma sie nadal dac zaimportowac (test logiki, --selftest).
_QT_BASE = QWidget if QT_BINDING else object


class Notatnik(_QT_BASE):
    """Jedno okno: przedmioty po lewej, tekst po prawej, zapis sam."""

    def __init__(self, settings: Settings):
        super().__init__()
        self.settings = settings
        self.nb = Notebook(settings.root, settings=settings)
        self.dirty = False
        self.last_edit = _dt.datetime.now()
        self.shortcuts: list = []

        self.setWindowTitle(APP_NAME)
        self.resize(1024, 700)

        # gora: nazwa, dzien
        self.title = QLabel(APP_NAME)
        self.title.setStyleSheet("font-size: 17px; font-weight: 600;")
        self.day_label = QLabel("")
        self.day_label.setStyleSheet("font-size: 15px;")
        prev_day = QPushButton("\u25c0")
        next_day = QPushButton("\u25b6")
        prev_day.setFixedWidth(40)
        next_day.setFixedWidth(40)
        prev_day.setToolTip("Poprzedni dzien")
        next_day.setToolTip("Nastepny dzien")
        prev_day.clicked.connect(lambda: self.shift_day(-1))
        next_day.clicked.connect(lambda: self.shift_day(1))

        top = QHBoxLayout()
        top.addWidget(self.title)
        top.addSpacing(16)
        top.addWidget(prev_day)
        top.addWidget(self.day_label)
        top.addWidget(next_day)
        top.addStretch(1)

        # lewa strona: przedmioty
        self.subjects = QListWidget()
        self.subjects.setFixedWidth(190)
        self.subjects.itemSelectionChanged.connect(self.on_subject_changed)
        add_subject = QPushButton("+ Przedmiot")
        add_subject.clicked.connect(self.add_subject)

        left = QVBoxLayout()
        left.addWidget(QLabel("Przedmioty"))
        left.addWidget(self.subjects, 1)
        left.addWidget(add_subject)

        left_box = QWidget()
        left_box.setLayout(left)

        # srodek: tekst
        self.editor = QTextEdit()
        self.editor.setAcceptRichText(False)
        self.editor.textChanged.connect(self.on_text)
        self.apply_look()

        self.status = QLabel("")
        self.status.setStyleSheet(
            "font-size: 13px; color: #5a5a5a; padding: 2px 4px;"
        )
        save_now = QPushButton("Zapisz teraz")
        save_now.clicked.connect(lambda: self.save_now(force=True))
        new_note = QPushButton("Nowa notatka")
        new_note.clicked.connect(self.new_note)
        open_folder = QPushButton("Otworz folder")
        open_folder.clicked.connect(self.open_folder)
        smaller = QPushButton("A-")
        bigger = QPushButton("A+")
        smaller.setFixedWidth(44)
        bigger.setFixedWidth(44)
        smaller.setToolTip("Mniejszy tekst")
        bigger.setToolTip("Wiekszy tekst")
        smaller.clicked.connect(lambda: self.change_font(-1))
        bigger.clicked.connect(lambda: self.change_font(1))

        bottom = QHBoxLayout()
        bottom.addWidget(self.status, 1)
        bottom.addWidget(new_note)
        bottom.addWidget(save_now)
        bottom.addWidget(open_folder)
        bottom.addSpacing(10)
        bottom.addWidget(smaller)
        bottom.addWidget(bigger)

        right = QVBoxLayout()
        right.addWidget(self.editor, 1)
        right.addLayout(bottom)

        right_box = QWidget()
        right_box.setLayout(right)

        split = QSplitter()
        split.addWidget(left_box)
        split.addWidget(right_box)
        split.setChildrenCollapsible(False)

        main = QVBoxLayout()
        main.addLayout(top)
        main.addWidget(split, 1)
        self.setLayout(main)

        self.autosave = QTimer(self)
        self.autosave.setInterval(1000)
        self.autosave.timeout.connect(self.on_tick)
        self.autosave.start()

        self._shortcut("Ctrl+S", lambda: self.save_now(force=True))
        self._shortcut("Ctrl+N", self.new_note)
        self._shortcut("Ctrl+Q", self.close)
        self._shortcut("Ctrl++", lambda: self.change_font(1))
        self._shortcut("Ctrl+=", lambda: self.change_font(1))
        self._shortcut("Ctrl+-", lambda: self.change_font(-1))

        self.reload_subjects()
        self.load_day()

    def _shortcut(self, sequence: str, handler) -> None:
        shortcut = QShortcut(QKeySequence(sequence), self)
        shortcut.activated.connect(handler)
        self.shortcuts.append(shortcut)

    # -- wyglad ------------------------------------------------------------
    def apply_look(self) -> None:
        size = self.settings.number("font_size", 15)
        family = pick_font_family(self.settings.text("font_family"))
        font = QFont()
        if family:
            font.setFamily(family)
        font.setPointSize(size)
        try:
            if hasattr(QFont, "SpacingType"):
                font.setLetterSpacing(
                    QFont.SpacingType.AbsoluteSpacing,
                    self.settings.decimal("letter_spacing", 0.4),
                )
            else:  # pragma: no cover - PyQt5
                font.setLetterSpacing(
                    QFont.AbsoluteSpacing,
                    self.settings.decimal("letter_spacing", 0.4),
                )
        except Exception:
            pass
        self.editor.setFont(font)
        background = self.settings.text("background") or "#FCF8EC"
        foreground = self.settings.text("foreground") or "#1A1A1A"
        if not QColor(background).isValid():
            background = "#FCF8EC"
        if not QColor(foreground).isValid():
            foreground = "#1A1A1A"
        self.editor.setStyleSheet(
            "QTextEdit {"
            f" background: {background}; color: {foreground};"
            " border: 0; padding: 26px 32px;"
            " selection-background-color: #ffe08a;"
            " selection-color: #1a1a1a;"
            "}"
        )

    def apply_spacing(self) -> None:
        percent = self.settings.number("line_height", 160)
        fmt = QTextBlockFormat()
        try:
            fmt.setLineHeight(percent, _line_height_proportional())
        except Exception:
            return
        cursor = QTextCursor(self.editor.document())
        cursor.select(_selection_document())
        cursor.mergeBlockFormat(fmt)

    # -- przedmioty i dni --------------------------------------------------
    def reload_subjects(self, select: str | None = None) -> None:
        wanted = select or self.nb.subject
        self.subjects.blockSignals(True)
        self.subjects.clear()
        for name in self.nb.subjects():
            self.subjects.addItem(QListWidgetItem(name))
        self.subjects.blockSignals(False)
        for row in range(self.subjects.count()):
            item = self.subjects.item(row)
            if item.text() == wanted:
                self.subjects.setCurrentRow(row)
                break
        else:
            if self.subjects.count():
                self.subjects.setCurrentRow(0)

    @property
    def current_subject(self) -> str:
        item = self.subjects.currentItem()
        return item.text() if item else self.nb.subject

    def on_subject_changed(self) -> None:
        subject = self.current_subject
        if subject == self.nb.subject:
            return
        # Najpierw zapis do starego przedmiotu, potem przelaczenie.
        self.save_now()
        self.nb.subject = subject
        self.load_day()

    def load_day(self) -> None:
        self.nb.subject = self.current_subject
        text = self.nb.load()
        self.editor.blockSignals(True)
        self.editor.setPlainText(text)
        self.editor.blockSignals(False)
        self.apply_spacing()
        self.dirty = False
        self.last_edit = _dt.datetime.now()
        self.update_day_label()
        self.update_title()
        self.set_status("gotowe" if text else "pusty dzien - pisz")

    def update_day_label(self) -> None:
        if self.nb.is_today():
            self.day_label.setText("dzisiaj")
        else:
            self.day_label.setText(self.nb.day.strftime("%d.%m.%Y"))

    def update_title(self) -> None:
        self.setWindowTitle(f"{APP_NAME} - {self.nb.subject}")

    def shift_day(self, days: int) -> None:
        self.save_now()
        self.nb.shift_day(days)
        self.load_day()

    def add_subject(self) -> None:
        name, accepted = QInputDialog.getText(
            self, "Nowy przedmiot", "Nazwa przedmiotu:"
        )
        if not accepted or not name.strip():
            return
        clean = self.nb.ensure_subject(name)
        self.reload_subjects(select=clean)

    # -- zapis -------------------------------------------------------------
    def on_text(self) -> None:
        self.dirty = True
        self.last_edit = _dt.datetime.now()
        self.set_status("piszesz...")

    def on_tick(self) -> None:
        if not self.dirty:
            return
        wait = max(1, self.settings.number("autosave_seconds", 4))
        idle = (_dt.datetime.now() - self.last_edit).total_seconds()
        if idle >= wait:
            self.save_now()

    def save_now(self, force: bool = False) -> None:
        text = self.editor.toPlainText()
        # Pusty dzien nie tworzy pustego pliku - dopiero pisanie zaklada notatke.
        if not text.strip() and not self.nb.path_for().exists():
            self.dirty = False
            return
        changed = self.nb.save(text, force=force)
        self.dirty = False
        if changed and self.nb.saved_at:
            self.set_status(f"zapisano {self.nb.saved_at.strftime('%H:%M')}")
        elif force:
            self.set_status(f"bez zmian - {_dt.datetime.now().strftime('%H:%M')}")

    def set_status(self, text: str) -> None:
        self.status.setText(text)
        if self.nb.saved_at and text.startswith("zapisano"):
            self.status.setToolTip(
                f"Plik: {self.nb.path_for()}\n"
                f"Kopie: {self.nb.root / BACKUP_DIR / self.nb.subject}"
            )

    def new_note(self) -> None:
        text = self.nb.new_note(self.editor.toPlainText())
        self.editor.setPlainText(text)
        self.apply_spacing()
        cursor = self.editor.textCursor()
        try:
            cursor.movePosition(
                QTextCursor.MoveOperation.End
                if hasattr(QTextCursor, "MoveOperation") else QTextCursor.End
            )
        except Exception:
            pass
        self.editor.setTextCursor(cursor)
        self.editor.setFocus()
        self.on_text()
        self.save_now()

    def change_font(self, delta: int) -> None:
        size = self.settings.number("font_size", 15) + delta
        size = max(11, min(28, size))
        self.settings.data["font_size"] = str(size)
        self.settings.save()
        self.apply_look()
        self.apply_spacing()

    def open_folder(self) -> None:
        folder = self.nb.folder()
        try:
            folder.mkdir(parents=True, exist_ok=True)
        except OSError:
            return
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(folder)))

    def closeEvent(self, event) -> None:  # noqa: N802 - nazwa z Qt
        self.save_now(force=True)
        event.accept()


def run_gui(settings: Settings) -> int:
    app = QApplication(sys.argv[:1])
    app.setApplicationName(APP_NAME)
    app.setApplicationVersion(APP_VERSION)
    window = Notatnik(settings)
    window.showMaximized()
    return app.exec() if hasattr(app, "exec") else app.exec_()


def qt_selftest() -> int:
    """Test okna bez ekranu: pisze tekst, czeka na autozapis, sprawdza plik."""
    if not QT_BINDING:
        print("QT-SELFTEST: brak Qt (Python bez PyQt)")
        return 2
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        settings = Settings(base / "notatnik.conf")
        settings.data["root"] = str(base / "Notatki")
        settings.data["autosave_seconds"] = "1"
        settings.save()
        app = QApplication([])
        window = Notatnik(settings)
        window.show()
        window.editor.setPlainText("Notatka z testu.\nDruga linia.\n")
        # Autozapis to timer: trzeba dac mu prawdziwy czas, nie tylko processEvents.
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline and not window.nb.saved_at:
            app.processEvents()
            time.sleep(0.05)
        target = window.nb.path_for()
        assert window.nb.saved_at, "autozapis nie zadzialal w 8 sekund"
        assert target.is_file(), f"brak pliku {target}"
        assert "Notatka z testu." in target.read_text(encoding="utf-8")
        window.close()
        print(f"QT-SELFTEST OK ({QT_BINDING}, plik {target.name})")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        prog="notatnik",
        description="Notatnik - notatki, ktore zapisuja sie same w folderach.",
    )
    parser.add_argument("--version", action="version",
                        version=f"{APP_NAME} {APP_VERSION}")
    parser.add_argument("--selftest", action="store_true",
                        help="sprawdz logike zapisu bez uruchamiania okna")
    parser.add_argument("--qt-selftest", action="store_true",
                        help="sprawdz okno bez ekranu (dla CI)")
    args = parser.parse_args(argv)

    if args.selftest:
        return selftest()
    if args.qt_selftest:
        return qt_selftest()
    if not QT_BINDING:
        print(
            "Notatnik potrzebuje Qt dla Pythona.\n"
            "Zainstaluj: sudo apt install python3-pyqt6",
            file=sys.stderr,
        )
        return 1

    return run_gui(Settings())


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
