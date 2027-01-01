# Hoboken Engine

*[English](README.en.md)*

**Superhero League of Hoboken** (Legend Entertainment, 1994) nativ auf Mac, Windows, Linux und Steam Deck, ohne DOSBox.

**Spieldaten sind nicht enthalten.** Du brauchst deine eigene Kopie des Spiels.

![Hauptquartier](docs/game.png)

## Herunterladen

Alle Versionen liegen auf der [Release-Seite](https://github.com/Schnubbirunkel/hoboken-engine/releases/latest).

- **Mac** (Apple Silicon und Intel): `.dmg` öffnen und die App in den Programme-Ordner ziehen. Beim ersten Start blockiert macOS die App: Systemeinstellungen > Datenschutz & Sicherheit > „Dennoch öffnen“.
- **Windows**: `.exe` starten. Bei einer Warnung auf „Weitere Informationen“ und „Trotzdem ausführen“ klicken.
- **Linux und Steam Deck**: `.AppImage` ausführbar machen und starten. Auf dem Deck als Steam-fremdes Spiel hinzufügen und das Layout „Gamepad“ wählen.

Dann den Ordner mit `SLH.EXE` auswählen oder ins Fenster ziehen. `F11` oder `Alt+Enter` schaltet das Vollbild um, `F12` öffnet die Einstellungen. Der Spielordner wird nie verändert.

![Einstellungen](docs/settings.png)

## Updates

Die App sucht beim Start und danach alle sechs Stunden auf GitHub nach einer neuen Version und zeigt sie oben rechts an. Unter `F12` > „Update“ lädt ein Klick sie herunter, prüft die Prüfsumme, tauscht die App aus und startet sie neu. Version 0.3.1 kann das noch nicht. RecompLauncher wird erkannt (`RECOMPLAUNCHER=1`): Dort ist der Updater aus, und Einstellungen und Spielstände liegen im Datenordner des Launchers. Andere Launcher, die Updates selbst verwalten, schalten das mit `--no-update` oder der Umgebungsvariable `HOBOKEN_NO_UPDATE=1` ab.

## Was drin ist

- frei skalierbares Bild in 4:3 wie auf alten Monitoren oder pixelgenau, Vollbild unterhalb der Notch
- Grafikfilter und Scanlines
- AdLib-Musik oder Roland MT-32, Lautstärke für Musik und Stimmen getrennt
- Controller mit frei wählbarer Belegung und einstellbaren Sticks
- Hinweise, was gegen Zustände wie „Paranoid“ hilft (Maus darauf halten), und am Lagerschrank ein Knopf für die beste Ausrüstung
- Cloud-Spielstände über das eigene Google Drive
- Komplette deutsche Übersetzung eingebaut, Menü außerdem auf Englisch, Französisch und Spanisch

**Laufen mit der Tastatur:** Pfeiltasten, zwei zusammen gedrückt (z. B. hoch und rechts) = diagonal. Der Ziffernblock und Pos1, Bild auf, Ende, Bild ab gehen ebenso.

## Controller

![Controller](docs/controller.png)

Alles lässt sich umbelegen: `F12` (oder Select) > „Controller“. Dort bekommt jeder Knopf seine Aktion, und für die Sticks gibt es Aufgabe (Mauszeiger, Laufen, aus), Tempo, Totzone und Ansprechverhalten. Ein Druck auf einen Knopf springt zu seiner Zeile, links/rechts ändert sie. Die Voreinstellung:

| Eingabe | Wirkung |
|---|---|
| Linker / rechter Stick | Mauszeiger, schnell / präzise |
| A oder R2 / B oder L2 | Linksklick / Rechtsklick (Hilfe) |
| X | Enter |
| Y oder Start | Spielmenü (Speichern, Laden) |
| Steuerkreuz | Laufen, zwei Richtungen zusammen = diagonal |
| L1 / R1 | Bild auf / Bild ab |
| Linken Stick drücken | schreibt Datum und Uhrzeit, praktisch als Name für Spielstände |
| Rechten Stick drücken | Esc |
| Select | Einstellungen |

Während des Intros überspringt Start den ganzen Vorspann. Mit der Tastatur geht das mit `Esc`, mit der Maus über den Knopf „Intro überspringen“ oben rechts.

Select und Start zusammen öffnen die Einstellungen immer, auch wenn kein Knopf mehr damit belegt ist.

## Roland MT-32

Wähle „Musikgerät: Roland MT-32“ und den Ordner mit deinen eigenen ROM-Dateien eines MT-32 oder CM-32L (Control- und PCM-ROM). Sie sind geschützt und nicht enthalten. Ohne sie läuft die Musik weiter über AdLib.

## Deutsche Übersetzung

Mit `F12` > „Sprache“ > Deutsch und einem Neustart des Spiels sind die Spieltexte deutsch, mit Umlauten, Artikeln und Fällen. Die Namen der Helden und Gegner sowie Knöpfe, die im Original Bilder sind (SYSTEM, HERO, DONE …), bleiben englisch.

Die Übersetzung liegt verschlüsselt in [lang/de.pack](lang/de.pack). Der Schlüssel wird aus der Datei `HOBOSTR.DAT` deiner eigenen Spielkopie berechnet. Ohne das Spiel lässt sie sich weder lesen noch laden.

Eigene Sprachpakete sind Textdateien wie `hoboken-fr.lang`: ins Fenster ziehen, Spiel neu starten. Das Format steht in [src/langpack.h](src/langpack.h), [tools/seal.py](tools/seal.py) ver- und entschlüsselt sie.

## Cloud-Spielstände

Man meldet sich mit Google an, indem man einen kurzen Code am Handy eingibt. Die Spielstände liegen im Ordner „Hoboken Engine“ des eigenen Google Drive. Das Programm sieht nur Dateien, die es selbst angelegt hat. Haben zwei Geräte denselben Stand geändert, bleiben beide erhalten.

In den fertigen Downloads ist das ab Version 0.5.1 eingerichtet. Wer selbst baut, braucht eine eigene Registrierung bei Google, siehe [Cloud saves](README.en.md#cloud-saves).

## So funktioniert es

Das Spiel hat keine Skriptdateien, seine Logik steckt als Maschinencode in `SLH.EXE`. Die Engine lädt diese Datei aus deiner Kopie und führt sie auf einem eingebauten 16-Bit-Interpreter aus. Grafik, Ton, Eingabe und Dateien übernimmt nativer Code. Es ist also kein Quellcode-Port, und es wird kein Originalcode verteilt.

## Stand

Früher Prototyp. Getestet sind Intro, Hauptquartier, Heldenauswahl, Karte, ein kompletter Kampf, die Gruppenübersicht, die Missionsliste sowie Speichern und Laden. Noch nicht getestet: ein kompletter Durchlauf, der Klang des MT-32 mit echten ROMs und die Cloud gegen Googles echten Dienst.

## Selbst bauen

    cmake -S . -B build && cmake --build build --config Release

SDL3, ymfm und mt32emu lädt CMake selbst. Lizenzen: dieses Projekt MIT, SDL3 zlib, ymfm BSD-3-Clause, mt32emu (Munt) LGPL 2.1 oder neuer, siehe [THIRD-PARTY.txt](THIRD-PARTY.txt).

Keine Verbindung zu den Rechteinhabern des Spiels.

[Datenschutz](PRIVACY.md) · [Nutzungsbedingungen](TERMS.md)
