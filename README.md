# DDAccess - Dungeons & Dragons: Chronicles of Mystara

Accessibility mod for blind players. Speech, tones and orientation for both arcade games of the collection.

**Pre-release 0.2.3.** Unofficial fan project, not connected with Capcom, Iron Galaxy or Wizards of the Coast. It contains no game files; you need your own copy of the game.

*Die deutsche Anleitung steht weiter unten: [Deutsch](#deutsch)*

## English

### About the game

Dungeons & Dragons: Chronicles of Mystara brings two Capcom arcade brawlers to the PC: **Tower of Doom** and **Shadow over Mystara**. Alone or with up to four players you fight side-scrolling battles against kobolds, gnolls, ogres and dragons, with weapons, spells and thrown items. You find treasure, buy supplies between the stages and decide which way the group takes.

Steam page: https://store.steampowered.com/app/229480/

### Features

- **Menus:** main menu, options, chapter and difficulty select, pause, pop-ups and challenges are spoken with value and position, by a voice in the language of the game (SAPI, OneCore or your screen reader).
- **Finding enemies:** the nearest enemy sounds from its direction, faster means closer. Low = other line, bright = on your line, very bright = you can hit it now. Bosses have their own tone, enemies with ranged attacks sound harsh, shots flying at you give a warning.
- **Announcements:** new enemy groups with side and number, boss health, area clear, your health, level, money and the selected item.
- **Items:** tones for items, crates and chests, names of what you collect, amounts left after use, signs, chests that need a key.
- **Texts of the arcade games:** story, dialogues, shops and path choices.
- **Character select and name entry** are spoken. In Tower of Doom you move a hand over four figures: hold a direction until the next name is spoken.
- **Controls** are announced before the first fight, with the real button assignment. The game waits until you press a button.
- **Making it easier (all off at first, each with its own switch):** unlimited health, always enough silver, no time limit (Tower of Doom).
- **Mod menu** with all switches and volumes. It opens before the game on the first start; the game stands still while it is open.

### Installation

1. Download `DDAccess_0.2.3.zip` from the [releases page](https://github.com/grybyx/DDCOM-Access/releases).
2. Quit the game. In Steam, right-click the game, choose Manage, then Browse local files. The folder contains `ManaGame.exe`.
3. Unpack the ZIP into this folder and overwrite existing files.
4. Start the game through Steam. The mod menu opens first and speaks. Save starts the game.

To remove the mod, delete `xinput1_3.dll` and the folder `DDAccess`.

Requirements: the Steam version of the game, Windows, and a Windows voice for the language of the game (German or English).

### Keys

| Function | Keyboard | Controller |
| --- | --- | --- |
| Mod menu | F11 | hold View, click the right stick |
| Status: health, item, money, nearest enemy | F5 | L3 |
| Surroundings: enemies and items | F8 | R3 |
| Read menu again / repeat selection or last text | F2 / F3 | - |
| Announce controls | F4 | - |
| Play all tones | F6 | - |
| Speech rate faster / slower | F7 / Shift+F7 | - |
| Last announcement | F9 | can be set |
| Stop speech | Ctrl or F10 | can be set |
| Marker in the log | F12 | - |
| Quit the game | Alt+F4 | - |

Standard controls of the game: A attacks, picks up and opens, B jumps, Y chooses an item or spell, X uses it.

### Online play

Not tested online, use it there at your own risk. The mod only reads the game online: the mod menu and all helps that make the game easier are locked. The lock works through the lobby screens of the game.

### Known limitations

- Pre-release: everything new in 0.2.2 and 0.2.3 has only been checked in a test program, not yet in the running game. Shadow over Mystara has been played less than Tower of Doom.
- Not yet tried in the game: most bosses, shops, path choices in Shadow over Mystara, the helps, OneCore and screen reader output.
- Some spells and the equipment on the ground in Shadow over Mystara only have general names.
- The mod speaks German and English. If the game runs in French, Italian or Spanish, the mod speaks English and reads the game texts with an English voice.
- Pictures and cutscenes without text are not described. There is no scene description by an AI model yet.
- With several players the mod helps one of them: the first active player, or the one set in the mod menu under Fighting.
- Only for the Steam version for Windows.

### Reporting problems

Switch on "Verbose log" in the mod menu under More settings and play to the spot again. Set a marker there with F12, then run DDAccess_Daten_sammeln.bat and send the ZIP file. You can open an issue here on GitHub.

### Building

`build.sh` needs Linux with clang, lld, llvm-dlltool and Go. `PRISM=<unpacked Prism 0.18.4> ./package.sh` makes the ZIP.

### License and links

GPL-3.0, see [LICENSE](LICENSE). Parts by others: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

- Donation: https://buymeacoffee.com/blindretrogamer/
- More accessibility mods: https://github.com/grybyx/

## Deutsch

Zugänglichkeits-Mod für blinde Spieler. Sprache, Töne und Orientierung für beide Arcade-Spiele der Sammlung.

**Vorabversion 0.2.3.** Inoffizielles Fanprojekt ohne Verbindung zu Capcom, Iron Galaxy oder Wizards of the Coast. Es enthält keine Spieldateien, du brauchst das Spiel selbst.

### Über das Spiel

Dungeons & Dragons: Chronicles of Mystara bringt zwei Prügelspiele von Capcom aus der Spielhalle auf den PC: **Tower of Doom** und **Shadow over Mystara**. Allein oder mit bis zu vier Spielern kämpfst du dich seitwärts durch Kobolde, Gnolle, Oger und Drachen, mit Waffen, Zaubern und Wurfgegenständen. Du findest Schätze, kaufst zwischen den Abschnitten ein und entscheidest, welchen Weg die Gruppe nimmt.

Steam-Seite: https://store.steampowered.com/app/229480/

### Funktionen

- **Menüs:** Hauptmenü, Optionen, Kapitel- und Schwierigkeitswahl, Pause, Meldungen und Herausforderungen werden mit Wert und Position gesprochen, mit einer Stimme in der Sprache des Spiels (SAPI, OneCore oder dein Screenreader).
- **Gegner finden:** Der nächste Gegner tönt aus seiner Richtung, schneller heißt näher. Tief = andere Linie, hell = auf deiner Linie, ganz hell = du triffst ihn jetzt. Bosse haben einen eigenen Ton, Gegner mit Fernangriff klingen hart, heranfliegende Geschosse lösen eine Warnung aus.
- **Ansagen:** neue Gegnergruppen mit Seite und Anzahl, Bossenergie, Bereich frei, eigene Energie, Stufe, Geld und der gewählte Gegenstand.
- **Gegenstände:** Töne für Gegenstände, Kisten und Truhen, Namen des Eingesammelten, Restmenge nach dem Benutzen, Schilder, Truhen mit Schloss.
- **Texte der Arcade-Spiele:** Erzähltexte, Gespräche, Läden und die Wahl des Weges.
- **Charakterauswahl und Namenseingabe** werden gesprochen. In Tower of Doom bewegst du eine Hand über vier Figuren: Richtung gedrückt halten, bis der nächste Name kommt.
- **Steuerung:** Vor dem ersten Kampf sagt der Mod die echte Tastenbelegung an. Das Spiel wartet, bis du eine Taste drückst.
- **Erleichterungen (anfangs alle aus, einzeln schaltbar):** unbegrenzte Energie, immer genug Silber, kein Zeitlimit (Tower of Doom).
- **Mod-Menü** mit allen Schaltern und Lautstärken. Beim ersten Start öffnet es sich vor dem Spiel; das Spiel steht still, solange es offen ist.

### Installation

1. `DDAccess_0.2.3.zip` von der [Release-Seite](https://github.com/grybyx/DDCOM-Access/releases) herunterladen.
2. Das Spiel beenden. In Steam Rechtsklick auf das Spiel, Verwalten, Lokale Dateien durchsuchen. In dem Ordner liegt `ManaGame.exe`.
3. Das ZIP in diesen Ordner entpacken und vorhandene Dateien überschreiben.
4. Das Spiel über Steam starten. Zuerst öffnet sich das gesprochene Mod-Menü. Speichern startet das Spiel.

Zum Entfernen `xinput1_3.dll` und den Ordner `DDAccess` löschen.

Voraussetzungen: die Steam-Fassung des Spiels, Windows und eine Windows-Stimme für die Sprache des Spiels (Deutsch oder Englisch).

### Tasten

| Funktion | Tastatur | Controller |
| --- | --- | --- |
| Mod-Menü | F11 | Ansicht halten, rechten Stick drücken |
| Status: Energie, Gegenstand, Geld, nächster Gegner | F5 | L3 |
| Umgebung: Gegner und Gegenstände | F8 | R3 |
| Menü neu lesen / Auswahl oder letzten Text wiederholen | F2 / F3 | - |
| Steuerung ansagen | F4 | - |
| Alle Töne vorspielen | F6 | - |
| Sprechtempo schneller / langsamer | F7 / Umschalt+F7 | - |
| Letzte Ansage | F9 | einstellbar |
| Sprache stoppen | Strg oder F10 | einstellbar |
| Markierung im Protokoll | F12 | - |
| Spiel beenden | Alt+F4 | - |

Standardsteuerung des Spiels: A greift an, hebt auf und öffnet, B springt, Y wählt Gegenstand oder Zauber, X benutzt ihn.

### Online-Spiel

Online nicht getestet, Nutzung dort auf eigenes Risiko. Online liest der Mod nur: Das Mod-Menü und alle Erleichterungen sind gesperrt. Die Sperre hängt an den Lobby-Bildschirmen des Spiels.

### Bekannte Einschränkungen

- Vorabversion: Alles Neue aus 0.2.2 und 0.2.3 wurde nur in einem Testprogramm geprüft, noch nicht im laufenden Spiel. Shadow over Mystara wurde weniger gespielt als Tower of Doom.
- Noch nicht im Spiel ausprobiert: die meisten Bosse, Läden, Wegwahl in Shadow over Mystara, die Erleichterungen, Ausgabe über OneCore und Screenreader.
- Einige Zauber und die Ausrüstung am Boden haben in Shadow over Mystara nur allgemeine Namen.
- Der Mod spricht Deutsch und Englisch. Läuft das Spiel auf Französisch, Italienisch oder Spanisch, spricht der Mod Englisch und liest die Spieltexte mit englischer Stimme.
- Bilder und Zwischensequenzen ohne Text werden nicht beschrieben. Eine Szenenbeschreibung durch ein KI-Modell gibt es noch nicht.
- Zu mehreren hilft der Mod einem Spieler: dem ersten aktiven oder dem, der im Mod-Menü unter Kampf eingestellt ist.
- Nur für die Steam-Fassung unter Windows.

### Fehler melden

Im Mod-Menü unter Weitere Einstellungen "Ausführliches Protokoll" einschalten und die Stelle noch einmal spielen. Dort mit F12 eine Markierung setzen, danach DDAccess_Daten_sammeln.bat starten und die ZIP-Datei schicken. Du kannst hier auf GitHub ein Issue anlegen.

### Selbst bauen

`build.sh` braucht Linux mit clang, lld, llvm-dlltool und Go. `PRISM=<entpacktes Prism 0.18.4> ./package.sh` erzeugt das ZIP.

### Lizenz und Links

GPL-3.0, siehe [LICENSE](LICENSE). Fremde Bestandteile: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

- Donation: https://buymeacoffee.com/blindretrogamer/
- Weitere Zugänglichkeits-Mods: https://github.com/grybyx/
