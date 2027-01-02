# Hoboken Engine

*[English](README.md)*

**Superhero League of Hoboken** (Legend Entertainment, 1994) nativ auf Mac, Windows, Linux und Steam Deck, ohne DOSBox.

**Spieldaten sind nicht enthalten.** Du brauchst deine eigene Kopie des Spiels.

<a href="https://recomplauncher.com/game/hoboken-engine"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

![Hauptquartier](docs/game.png)

## Herunterladen

Alle Versionen liegen auf der [Release-Seite](https://github.com/Schnubbirunkel/hoboken-engine/releases/latest).

- **Mac** (Apple Silicon und Intel): `.dmg` öffnen und die App in den Programme-Ordner ziehen. Beim ersten Start blockiert macOS die App: Systemeinstellungen > Datenschutz & Sicherheit > „Dennoch öffnen“.
- **Windows**: `.exe` starten. Bei einer Warnung auf „Weitere Informationen“ und „Trotzdem ausführen“ klicken.
- **Linux und Steam Deck**: `.tar.gz` entpacken und im Ordner `hoboken-engine` starten. Auf dem Deck als Steam-fremdes Spiel hinzufügen und das Layout „Gamepad“ wählen. Es gibt auch ein `.AppImage`. Microsofts Scanner meldet es bei VirusTotal (`Wacatac.B!ml`), sehr wahrscheinlich ein Fehlalarm wegen der Verpackung: Dasselbe Programm in der `.tar.gz` wird nicht gemeldet.

Ab Version 0.8.3 bestätigt GitHub mit einer Signatur, woher jeder Download stammt. So lässt sich prüfen, dass eine Datei hier aus diesem Quellcode gebaut wurde: `gh attestation verify <Datei> -R Schnubbirunkel/hoboken-engine`

Dann den Ordner mit `SLH.EXE` auswählen oder ins Fenster ziehen. `F11` oder `Alt+Enter` schaltet das Vollbild um, `F12` öffnet die Einstellungen. Der Spielordner wird nie verändert.

![Einstellungen](docs/de/settings.png)

## Erfolge

![Erfolge](docs/de/achievements.png)

Es gibt 20 Erfolge. `F12` > „Erfolge“ zeigt sie mit deinem Fortschritt. Lädst du einen älteren Spielstand, werden alle freigeschaltet, die er schon enthält. Drei hinterlassen keine Spur im Spielstand und zählen erst ab Version 0.9.0: die Pizzaschachtel, das Selbstgespräch und die Niederlage. In [RecompLauncher](https://recomplauncher.com/game/hoboken-engine) zählen sie auch für dein Profil dort.

## Updates

Die App sucht beim Start und danach alle sechs Stunden auf GitHub nach einer neuen Version und zeigt sie oben rechts an. Unter `F12` > „Update“ lädt ein Klick sie herunter, prüft die Prüfsumme, tauscht die App aus und startet sie neu. Version 0.3.1 kann das noch nicht. RecompLauncher wird erkannt (`RECOMPLAUNCHER=1`): Dort ist der Updater aus, und Einstellungen und Spielstände liegen im Datenordner des Launchers. Bild, Ton und Sprache lassen sich direkt auf der Spielseite im Launcher einstellen. Andere Launcher, die Updates selbst verwalten, schalten das mit `--no-update` oder der Umgebungsvariable `HOBOKEN_NO_UPDATE=1` ab.

## Was drin ist

- frei skalierbares Bild in 4:3 wie auf alten Monitoren oder pixelgenau, Vollbild unterhalb der Notch
- Grafikfilter und Scanlines
- AdLib-Musik oder Roland MT-32, Lautstärke für Musik und Stimmen getrennt
- Controller mit frei wählbarer Belegung und einstellbaren Sticks
- [Hilfen im Spiel](#hilfen-im-spiel): Intro überspringen, Heilhinweise, Infos zu Gegenständen, beste Ausrüstung mit einem Klick
- Cloud-Spielstände über das eigene Google Drive
- Komplette deutsche Übersetzung eingebaut, Menü außerdem auf Englisch, Französisch und Spanisch

**Laufen mit der Tastatur:** Pfeiltasten, zwei zusammen gedrückt (z. B. hoch und rechts) = diagonal. Der Ziffernblock und Pos1, Bild auf, Ende, Bild ab gehen ebenso.

## Hilfen im Spiel

![Lagerschrank mit „Beste Ausrüstung“ und Hinweis zum Zustand „Strahlt“](docs/de/heroes.png)

- **Intro überspringen:** mit dem Knopf oben rechts, mit `Esc` oder mit Start am Controller.
- **Was hilft gegen den Zustand?** Halte die Maus auf „Paranoid“, „Strahlt“ oder einen anderen Zustand. Ein Hinweis zeigt, wie der Held ihn loswird und wie gut die Chancen stehen. Das klappt auf der Heldenseite, in der Gruppen-Übersicht und in der Kantine.
- **Beste Ausrüstung:** Am Lagerschrank gibt dieser Knopf dem gewählten Helden die stärksten Waffen und den besten Schutz aus dem Schrank. Was dadurch ersetzt wird, kommt zurück in den Schrank.
- **Lange Listen:** Das Mausrad scrollt die Liste unter der Maus.
- **Was kann der Gegenstand?** Halte die Maus kurz darauf, dann siehst du dasselbe wie über „Look“: auf der Heldenseite, am Lagerschrank, im Laden und in der Kantine.
- **Ausrüstung weitergeben:** Das geht auch unterwegs, im Original ist es nur gut versteckt. Wähle auf der Karte „Hero“, halte den Gegenstand fest und zieh ihn auf das Porträt eines anderen Helden. Mit dem Controller: A halten und mit dem Stick ziehen.
- **Helden schneller tauschen:** In der Kantine geht nach „Remove“ direkt „Add“. Im Original musst du erst oben auf das Porträt klicken.

## Controller

![Controller](docs/de/controller.png)

Alles lässt sich umbelegen: `F12` (oder Select) > „Controller“. Dort bekommt jeder Knopf seine Aktion, und für die Sticks gibt es Aufgabe (Mauszeiger, Laufen, aus), Tempo, Totzone und Ansprechverhalten. Ein Druck auf einen Knopf springt zu seiner Zeile, links/rechts ändert sie. Die Voreinstellung:

| Eingabe | Wirkung |
|---|---|
| Linker / rechter Stick | Mauszeiger, schnell / präzise |
| A oder R2 / Y oder L2 | Linksklick / Rechtsklick (Hilfe) |
| X / B | Ja (Enter) / Nein (Esc) |
| Start | Spielmenü (Speichern, Laden); das Spiel öffnet es nur in Räumen, auf der Karte auf „SYSTEM“ klicken |
| Steuerkreuz | Laufen, zwei Richtungen zusammen = diagonal |
| L1 halten | Zeiger langsam |
| R1 | eine Runde automatisch kämpfen |
| Linken Stick drücken | schreibt Datum und Uhrzeit, praktisch als Name für Spielstände |
| Rechten Stick drücken | automatisch bis zum Ende kämpfen |
| Select | Einstellungen |

Während des Intros überspringt Start den ganzen Vorspann.

Select und Start zusammen öffnen die Einstellungen immer, auch wenn kein Knopf mehr damit belegt ist.

## Roland MT-32

Wähle „Musikgerät: Roland MT-32“ und den Ordner mit deinen eigenen ROM-Dateien eines MT-32 oder CM-32L (Control- und PCM-ROM). Sie sind geschützt und nicht enthalten. Ohne sie läuft die Musik weiter über AdLib.

## Deutsche Übersetzung

Mit `F12` > „Sprache“ > Deutsch und einem Neustart des Spiels sind die Spieltexte deutsch, mit Umlauten, Artikeln und Fällen. Die Namen der Helden und Gegner sowie Knöpfe, die im Original Bilder sind (SYSTEM, HERO, DONE …), bleiben englisch.

Die Übersetzung liegt verschlüsselt in [lang/de.pack](lang/de.pack). Der Schlüssel wird aus der Datei `HOBOSTR.DAT` deiner eigenen Spielkopie berechnet. Ohne das Spiel lässt sie sich weder lesen noch laden.

Eigene Sprachpakete sind Textdateien wie `hoboken-fr.lang`: ins Fenster ziehen, Spiel neu starten. Das Format steht in [src/langpack.h](src/langpack.h), [tools/seal.py](tools/seal.py) ver- und entschlüsselt sie.

## Cloud-Spielstände

Man meldet sich mit Google an, indem man einen kurzen Code am Handy eingibt. Die Spielstände liegen im Ordner „Hoboken Engine“ des eigenen Google Drive. Das Programm sieht nur Dateien, die es selbst angelegt hat. Haben zwei Geräte denselben Stand geändert, bleiben beide erhalten.

In den fertigen Downloads ist das ab Version 0.5.1 eingerichtet. Wer selbst baut, braucht eine eigene Registrierung bei Google, siehe [Cloud saves](README.md#cloud-saves).

## So funktioniert es

Das Spiel hat keine Skriptdateien, seine Logik steckt als Maschinencode in `SLH.EXE`. Die Engine lädt diese Datei aus deiner Kopie und führt sie auf einem eingebauten 16-Bit-Interpreter aus. Grafik, Ton, Eingabe und Dateien übernimmt nativer Code. Es ist also kein Quellcode-Port, und es wird kein Originalcode verteilt.

## Stand

Spielbar, aber noch nicht komplett durchgespielt. Getestet sind Intro, Hauptquartier, Heldenauswahl, Lagerschrank, Karte, ein kompletter Kampf, die Gruppenübersicht, die Missionsliste, Speichern und Laden, MT-32-Musik mit echten ROMs und die Cloud-Anmeldung mit einem echten Google-Konto. Noch nicht geprüft: Läden, Gespräche und spätere Missionen in der deutschen Übersetzung.

**Fehler gefunden?** Bitte als [Issue](https://github.com/Schnubbirunkel/hoboken-engine/issues) melden und die Datei `hoboken.log` anhängen. Darin steht, was bei einem Fehler passiert ist. Sie liegt im Einstellungsordner: `~/Library/Application Support/HobokenEngine` (Mac), `%APPDATA%\HobokenEngine` (Windows), `~/.local/share/HobokenEngine` (Linux).

## Selbst bauen

    cmake -S . -B build && cmake --build build --config Release

SDL3, ymfm und mt32emu lädt CMake selbst. Lizenzen: dieses Projekt MIT, SDL3 zlib, ymfm BSD-3-Clause, mt32emu (Munt) LGPL 2.1 oder neuer, siehe [THIRD-PARTY.txt](THIRD-PARTY.txt).

Keine Verbindung zu den Rechteinhabern des Spiels.

[Datenschutz](PRIVACY.md) · [Nutzungsbedingungen](TERMS.md)
