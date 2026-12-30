/* Mod texts (German / English), language detection. */
#include "mod.h"

#define GAME_LANG_ADDR 0x938d80

typedef struct { const char* k; const char* de; const char* en; } Txt;

static const Txt g_txt[] = {
    { "rate", "Tempo", "Rate" },
    { "on", "an", "on" },
    { "off", "aus", "off" },
    { "of", "von", "of" },
    { "percent", "Prozent", "percent" },
    { "auto", "automatisch", "automatic" },
    { "lang_de", "Deutsch", "German" },
    { "lang_en", "Englisch", "English" },
    { "tonetest", "Tontest.", "Tone test." },

    /* mod menu */
    { "menu_title", "Mod-Menü", "Mod menu" },
    { "menu_discarded", "Verworfen.", "Discarded." },
    { "browser", "Öffne %s im Browser. Mit Alt und Tab kommst du zurück ins Spiel.", "Opening %s in the browser. Use Alt and Tab to return to the game." },

    { "m_readmenus", "Menüs vorlesen", "Read menus" },
    { "h_readmenus", "Liest die Menüs des Spiels vor: Hauptmenü, Optionen, Pause und Auswahllisten. Bei jedem Wechsel der Auswahl wird der Eintrag mit Position gesagt.", "Reads the game menus: main menu, options, pause and selection lists. Each time the selection changes, the entry and its position are spoken." },
    { "m_readdesc", "Beschreibungen vorlesen", "Read descriptions" },
    { "h_readdesc", "Sagt nach dem Menüeintrag auch die Beschreibung oder den Hilfetext, den das Spiel dazu einblendet.", "After a menu entry, also reads the description or help text the game shows for it." },
    { "m_readpopups", "Meldungen vorlesen", "Read pop-ups" },
    { "h_readpopups", "Liest Hinweisfenster und Rückfragen des Spiels vor, zum Beispiel Spiel beenden oder Speicherhinweise.", "Reads the game's message boxes and questions, for example quitting the game or save notices." },
    { "m_readnotif", "Herausforderungen ansagen", "Announce challenges" },
    { "h_readnotif", "Sagt Meldungen zu Herausforderungen und Belohnungen an, die das Spiel während des Spielens am Rand einblendet.", "Announces challenge and reward notifications the game shows at the side of the screen while playing." },
    { "m_gameann", "Spielansagen", "Game announcements" },
    { "h_gameann", "Sagt an, welches der beiden Spiele gewählt ist, Tower of Doom oder Shadow over Mystara, und wann das Arcade-Spiel startet oder endet.", "Announces which of the two games is selected, Tower of Doom or Shadow over Mystara, and when the arcade game starts or ends." },
    { "m_duck", "Spiel leiser bei Sprache", "Duck game for speech" },
    { "h_duck", "Während der Mod spricht, wird nur das Spiel leiser und danach wieder lauter.", "While the mod speaks, only the game gets quieter, then louder again." },
    { "m_ducktones", "Spiel leiser bei Tönen", "Duck game for tones" },
    { "h_ducktones", "Senkt die Lautstärke des Spiels auch während der Töne des Mods.", "Also lowers the game volume during the mod's tones." },
    { "m_ducklevel", "Lautstärke des Spiels beim Sprechen", "Game volume while speaking" },
    { "h_ducklevel", "Auf wie viel Prozent das Spiel leiser wird, solange der Mod spricht.", "To how many percent the game volume drops while the mod speaks." },
    { "m_voicede", "Deutsche Stimme", "German voice" },
    { "m_voiceen", "Englische Stimme", "English voice" },
    { "m_rate", "Sprechtempo", "Speech rate" },
    { "h_rate", "Von minus 10 bis 10. Im Spiel ändern F7 und Umschalt plus F7 das Tempo.", "From minus 10 to 10. In game, F7 and Shift plus F7 change the rate." },
    { "m_volume", "Lautstärke der Sprache", "Speech volume" },
    { "h_volume", "Lautstärke der Stimme in Prozent.", "Voice volume in percent." },
    { "m_everystart", "Mod-Menü bei jedem Start zeigen", "Show mod menu at every start" },
    { "h_everystart", "Öffnet dieses Menü bei jedem Spielstart vor dem Spiel.", "Opens this menu before the game at every start." },
    { "m_donate", "Donation", "Donation" },
    { "h_donate", "Öffnet die Spendenseite im Browser.", "Opens the donation page in the browser." },
    { "m_grybyx", "Accessibility Mods by Grybyx", "Accessibility Mods by Grybyx" },
    { "h_grybyx", "Öffnet die Seite mit weiteren Zugänglichkeits-Mods im Browser.", "Opens the page with more accessibility mods in the browser." },
    { "m_save", "Speichern", "Save" },
    { "m_discard", "Verwerfen", "Discard" },
    { "pos", "%d von %d", "%d of %d" },

    /* game */
    { "game_tod", "Tower of Doom", "Tower of Doom" },
    { "game_som", "Shadow over Mystara", "Shadow over Mystara" },
    { "game_selected", "Spiel: %s", "Game: %s" },
    { "game_started", "Arcade-Spiel läuft: %s", "Arcade game running: %s" },
    { "game_ended", "Arcade-Spiel beendet.", "Arcade game ended." },
    { "status_menu", "Kein Arcade-Spiel aktiv. Gewählt: %s.", "No arcade game running. Selected: %s." },
    { "status_none", "Kein Spiel gewählt.", "No game selected." },
    { "status_game", "%s läuft.", "%s is running." },
    { "marker", "Markierung %d", "Marker %d" },
    { "dumped", "Speicher und Menüdaten gesichert.", "Memory and menu data saved." },
    { "dump_none", "Kein Arcade-Spiel aktiv, nur Menüdaten gesichert.", "No arcade game running, menu data saved only." },
    { "lang_changed", "Sprache: %s", "Language: %s" },
    { "no_voice", "Für diese Sprache ist keine SAPI-Stimme installiert.", "No SAPI voice is installed for this language." },

    /* screens */
    { "scr_mainMenu", "Hauptmenü", "Main menu" },
    { "scr_options", "Optionen", "Options" },
    { "scr_controlConfig", "Steuerung", "Controls" },
    { "scr_dip", "Spielregeln", "House rules" },
    { "scr_vault", "Schatzkammer", "Vault" },
    { "scr_achievements", "Herausforderungen", "Challenges" },
    { "scr_leaderboards", "Bestenlisten", "Leaderboards" },
    { "scr_credits", "Mitwirkende", "Credits" },
    { "scr_howToPlay", "So wird gespielt", "How to play" },
    { "scr_createMatch", "Match erstellen", "Create match" },
    { "scr_findMatch", "Match suchen", "Find match" },
    { "scr_mpMatchLobby", "Lobby", "Lobby" },
    { "scr_matchLobby", "Lobby", "Lobby" },
    { "scr_trialMode", "Kapitelauswahl", "Chapter select" },
    { "scr_endMatchMenu", "Spielende", "End of game" },
    { "scr_commandList", "Bewegungsliste", "Command list" },
    { "popup", "Meldung", "Message" },
    { "unknown_item", "Eintrag %d von %d", "Entry %d of %d" },
    { "startscreen", "Startbildschirm. Start-Taste oder Eingabe drücken.", "Start screen. Press Start or Enter." },
    { "nosel", "Keine Menüauswahl erkannt.", "No menu selection recognized." },

    /* 0.2.0 */
    { "start", "D und D Access, Version %s, geladen.", "D and D Access, version %s, loaded." },
    { "menu_first", "Willkommen bei D und D Access, Version %s. Dies ist das Mod-Menü, das Spiel startet erst danach. Steuerkreuz oder Pfeiltasten wählen, A oder Eingabe öffnet ein Untermenü oder ändert den Wert, links und rechts ändern ebenfalls. Y oder F1 erklärt den Eintrag, B geht zurück. Speichern oder F11 startet das Spiel. Strg unterbricht die Sprache.", "Welcome to D and D Access, version %s. This is the mod menu, the game starts afterwards. D-pad or arrow keys select, A or Enter opens a submenu or changes the value, left and right change it too. Y or F1 explains the entry, B goes back. Save or F11 starts the game. Control stops speech." },
    { "menu_new", "D und D Access, Version %s. Das Mod-Menü hat neue Einträge für die Arcade-Spiele. Speichern oder F11 startet das Spiel, Y erklärt einen Eintrag.", "D and D Access, version %s. The mod menu has new entries for the arcade games. Save or F11 starts the game, Y explains an entry." },
    { "menu_first_b", "Zum Starten Speichern wählen oder F11 drücken.", "Choose Save or press F11 to start." },
    { "menu_hint", "Das Spiel ist angehalten. A öffnet und ändert, Y erklärt, B geht zurück, F11 speichert.", "The game is paused. A opens and changes, Y explains, B goes back, F11 saves." },
    { "menu_saved", "Gespeichert. Weiter im Spiel.", "Saved. Back to the game." },
    { "menu_saved_start", "Gespeichert. Das Spiel startet.", "Saved. The game starts." },
    { "menu_online", "Das Mod-Menü ist im Online-Spiel gesperrt.", "The mod menu is locked during online play." },
    { "submenu", "Untermenü", "submenu" },
    { "pixels", "Punkte", "pixels" },
    { "m_back", "Zurück", "Back" },
    { "h_back", "Eine Ebene zurück. Auch mit B oder Rücktaste.", "One level back. Also with B or Backspace." },
    { "h_save", "Speichert alle Einstellungen und schließt das Menü. Beim Start beginnt danach das Spiel. Auch mit F11 oder der Start-Taste.", "Saves all settings and closes the menu. At start, the game begins afterwards. Also with F11 or the Start button." },
    { "h_discard", "Stellt alle Werte auf den Stand beim Öffnen zurück und schließt das Menü.", "Restores all values to the state when the menu was opened and closes it." },
    { "s_speech", "Sprache und Stimme", "Speech and voice" },
    { "hs_speech", "Sprachausgabe, Sprache, Stimme, Tempo, Lautstärke und das Leiserstellen des Spiels.", "Speech output, language, voice, rate, volume and lowering the game." },
    { "s_read", "Vorlesen und Ansagen", "Reading and announcements" },
    { "hs_read", "Menüs, Gespräche, Gegenstände und Meldungen.", "Menus, dialogues, items and messages." },
    { "s_fight", "Kampf", "Fighting" },
    { "hs_fight", "Ortungston für Gegner und Bosse, Gegnernamen, Geschosse.", "Locating tone for enemies and bosses, enemy names, shots." },
    { "s_orient", "Orientierung und Gegenstände", "Orientation and items" },
    { "hs_orient", "Töne für Gegenstände, Kisten und Hindernisse.", "Tones for items, crates and obstacles." },
    { "s_health", "Lebensenergie", "Health" },
    { "hs_health", "Ansagen und Töne zur eigenen Energie.", "Announcements and tones for your own health." },
    { "s_volume", "Töne und Lautstärke", "Tones and volume" },
    { "hs_volume", "Lautstärke aller Töne und je Tongruppe, dazu der Tontest.", "Volume of all tones and per tone group, and the tone test." },
    { "s_ease", "Erleichterungen", "Making it easier" },
    { "hs_ease", "Hilfen, die das Spiel leichter machen. Einzeln schaltbar, alle anfangs aus, online immer aus.", "Helps that make the game easier. Each has its own switch, all off at first, always off online." },
    { "s_pad", "Controller", "Controller" },
    { "hs_pad", "Was die gedrückten Sticks auslösen.", "What the stick clicks do." },
    { "s_more", "Weitere Einstellungen", "More settings" },
    { "hs_more", "Steuerungsansage, Protokolle, Menü beim Start.", "Controls announcement, logs, menu at start." },
    { "m_output", "Sprachausgabe", "Speech output" },
    { "h_output", "SAPI: die klassischen Windows-Stimmen. OneCore: die neueren Windows-Stimmen. Screenreader: der Mod spricht über JAWS, NVDA oder einen anderen laufenden Screenreader, auch in Braille. Die Änderung gilt sofort.", "SAPI: the classic Windows voices. OneCore: the newer Windows voices. Screen reader: the mod speaks through JAWS, NVDA or another running screen reader, also in braille. Takes effect immediately." },
    { "out_sapi", "SAPI-Stimmen", "SAPI voices" },
    { "out_onecore", "OneCore-Stimmen", "OneCore voices" },
    { "out_reader", "Screenreader", "screen reader" },
    { "voice_reader", "bestimmt der Screenreader", "set by the screen reader" },
    { "no_reader", "Kein Screenreader gefunden, es spricht eine andere Stimme.", "No screen reader found, another voice is speaking." },
    { "no_prism", "Diese Sprachausgabe ist nicht verfügbar, SAPI spricht weiter.", "This speech output is not available, SAPI keeps speaking." },
    { "m_modlang", "Sprache des Mods", "Mod language" },
    { "h_modlang", "Automatisch folgt der Sprache des Spiels: Deutsch bei deutschem Spiel, sonst Englisch.", "Automatic follows the game language: German if the game runs in German, otherwise English." },
    { "h_voicede", "Die Stimme für deutsche Ansagen. Automatisch nimmt die erste passende.", "The voice for German speech. Automatic takes the first matching one." },
    { "h_voiceen", "Die Stimme für englische Ansagen. Automatisch nimmt die erste passende.", "The voice for English speech. Automatic takes the first matching one." },
    { "m_readdialogs", "Gespräche und Texte vorlesen", "Read dialogues and texts" },
    { "h_readdialogs", "Liest in den Arcade-Spielen Gespräche, Erzähltexte, Ladentexte und die Wahl des Weges vor. F3 wiederholt den letzten Text.", "Reads dialogues, story texts, shop texts and path choices in the arcade games. F3 repeats the last text." },
    { "m_readinv", "Gewählten Gegenstand ansagen", "Announce selected item" },
    { "h_readinv", "Sagt beim Durchschalten Gegenstand oder Zauber mit Anzahl, zum Beispiel: Dolch, 5.", "Says item or spell with its amount when you switch, for example: Dagger, 5." },
    { "m_readpick", "Aufgehobenes ansagen", "Announce pickups" },
    { "h_readpick", "Ton und Ansage für Silber und aufgehobene Gegenstände.", "Tone and announcement for silver and items you pick up." },
    { "m_enemytone", "Ortungston für Gegner", "Enemy locating tone" },
    { "h_enemytone", "Der nächste Gegner tönt aus seiner Richtung, je näher, desto schneller. Tief heißt: andere Linie. Steigt der Ton, geh nach oben, fällt er, geh nach unten. Hell heißt: auf deiner Linie. Ganz hell heißt: du triffst ihn jetzt. Ein harter Klang steht für Gegner mit Fernangriff.", "The nearest enemy sounds from its direction, faster means closer. Low means another line: if the tone rises, move up, if it falls, move down. Bright means on your line. Very bright means you can hit it now. A harsh sound stands for enemies with ranged attacks." },
    { "m_linetol", "Breite der Linie", "Line width" },
    { "h_linetol", "Wie genau du auf der Höhe des Gegners stehen musst, damit der Ton hell wird. Kleiner heißt genauer. Normal ist 12.", "How exactly you must be level with the enemy for the bright tone. Smaller means more exact. Normal is 12." },
    { "m_bosstone", "Eigener Ton für Bosse", "Separate tone for bosses" },
    { "h_bosstone", "Bosse haben einen eigenen, sägenden Ton. Höhe und Tempo bedeuten dasselbe wie beim Gegnerton.", "Bosses have their own sawing tone. Pitch and speed mean the same as for the enemy tone." },
    { "m_shot", "Warnung vor Geschossen", "Warning of shots" },
    { "h_shot", "Zwei kurze hohe Töne von der Seite, wenn auf deiner Linie etwas auf dich zufliegt.", "Two short high tones from the side when something flies towards you on your line." },
    { "m_enemynames", "Neue Gegner ansagen", "Announce new enemies" },
    { "h_enemynames", "Sagt neue Gruppen an, zum Beispiel: Rechts: 3 Kobolde. Links: Ghul.", "Announces new groups, for example: Right: 3 kobolds. Left: ghoul." },
    { "m_bosshp", "Energie der Bosse ansagen", "Announce boss health" },
    { "h_bosshp", "Bei 75, 50 und 25 Prozent.", "At 75, 50 and 25 percent." },
    { "m_defeated", "Ton für besiegte Gegner", "Tone for defeated enemies" },
    { "h_defeated", "Ein fallender Ton aus der Richtung des besiegten Gegners.", "A falling tone from the direction of the defeated enemy." },
    { "m_clear", "Bereich frei melden", "Announce area clear" },
    { "h_clear", "Ton und Ansage, wenn kein Gegner mehr da ist.", "Tone and announcement when no enemy is left." },
    { "m_player", "Eigener Spieler", "Your player" },
    { "h_player", "Automatisch nimmt den ersten aktiven Spieler. Spielst du zu mehreren auf einem anderen Platz, stell ihn hier ein.", "Automatic takes the first active player. If you play in another place with several players, set it here." },
    { "player1", "Spieler 1", "player 1" },
    { "player2", "Spieler 2", "player 2" },
    { "player3", "Spieler 3", "player 3" },
    { "player4", "Spieler 4", "player 4" },
    { "m_itemtone", "Ton für Gegenstände und Kisten", "Tone for items and crates" },
    { "h_itemtone", "Ist kein Gegner in der Nähe, klingt der nächste Gegenstand wie eine kleine Glocke, eine Kiste oder Truhe wie zwei Klopfer. Steigend heißt weiter oben, fallend weiter unten.", "When no enemy is near, the nearest item sounds like a small bell, a crate or chest like two knocks. Rising means further up, falling further down." },
    { "m_itemhint", "Gegenstand beim Erreichen ansagen", "Announce item when reached" },
    { "h_itemhint", "Sagt, worauf du stehst oder welche Kiste in Reichweite ist.", "Says what you are standing on or which crate is in reach." },
    { "m_wall", "Hindernis-Ton", "Obstacle tone" },
    { "h_wall", "Ein Rauschen, wenn du in eine Richtung drückst und nicht weiterkommst: Wand, Bildrand oder Hindernis.", "A noise when you push in a direction and cannot get on: wall, screen edge or obstacle." },
    { "m_hpsay", "Energie ansagen", "Announce health" },
    { "h_hpsay", "Bei 75, 50 und 25 Prozent oder nach jedem Treffer. L3 oder F5 sagt sie jederzeit.", "At 75, 50 and 25 percent or after every hit. L3 or F5 says it at any time." },
    { "hp_steps", "bei 75, 50 und 25 Prozent", "at 75, 50 and 25 percent" },
    { "hp_all", "nach jedem Treffer", "after every hit" },
    { "m_hptone", "Töne für Schaden und Heilung", "Tones for damage and healing" },
    { "h_hptone", "Tiefer Ton bei Schaden, steigender Ton bei Heilung.", "Low tone for damage, rising tone for healing." },
    { "m_low", "Herzschlag bei wenig Energie", "Heartbeat at low health" },
    { "h_low", "Zwei dumpfe Schläge, solange du unter 30 Prozent hast.", "Two dull beats while you are below 30 percent." },
    { "m_tonevol", "Lautstärke aller Töne", "Volume of all tones" },
    { "h_tonevol", "Grundlautstärke der Mod-Töne in Prozent.", "Basic volume of the mod tones in percent." },
    { "m_volenemy", "Lautstärke Gegner", "Volume enemies" },
    { "m_volboss", "Lautstärke Bosse", "Volume bosses" },
    { "m_volitems", "Lautstärke Gegenstände", "Volume items" },
    { "m_volhealth", "Lautstärke Energie", "Volume health" },
    { "m_voledge", "Lautstärke Hindernisse", "Volume obstacles" },
    { "h_volgroup", "Lautstärke dieser Tongruppe, 100 Prozent ist normal, 0 ist stumm.", "Volume of this tone group, 100 percent is normal, 0 is silent." },
    { "m_tonetest", "Alle Töne vorspielen", "Play all tones" },
    { "h_tonetest", "Erklärt und spielt jeden Ton des Mods. Jede Taste bricht ab. Im Spiel mit F6.", "Explains and plays every tone of the mod. Any key stops. In game with F6." },
    { "m_easehp", "Unbegrenzte Lebensenergie", "Unlimited health" },
    { "h_easehp", "Deine Energie wird sofort wieder aufgefüllt. Ein Angriff, der auf einmal alles abzieht, kann dich trotzdem besiegen.", "Your health is refilled at once. An attack that takes everything at once can still defeat you." },
    { "m_easesilver", "Immer genug Silber", "Always enough silver" },
    { "h_easesilver", "Du hast immer 9999 Silber, zum Beispiel für die Läden.", "You always have 9999 silver, for example for the shops." },
    { "m_easetime", "Zeitlimit aus", "No time limit" },
    { "h_easetime", "Hält die Uhr des Abschnitts an. Wirkt nur in Tower of Doom.", "Stops the clock of the stage. Only works in Tower of Doom." },
    { "m_padl3", "Linken Stick drücken, L3", "Left stick click, L3" },
    { "h_padl3", "Das Spiel selbst bekommt diese Taste dann nicht.", "The game itself does not get this button then." },
    { "m_padr3", "Rechten Stick drücken, R3", "Right stick click, R3" },
    { "h_padr3", "Das Spiel selbst bekommt diese Taste dann nicht.", "The game itself does not get this button then." },
    { "pad_none", "nichts", "nothing" },
    { "pad_status", "Status sagen", "say status" },
    { "pad_around", "Umgebung sagen", "say surroundings" },
    { "pad_repeat", "letzte Ansage wiederholen", "repeat last announcement" },
    { "pad_stop", "Sprache stoppen", "stop speech" },
    { "m_padmenu", "Mod-Menü mit Ansicht und R3", "Mod menu with View and R3" },
    { "h_padmenu", "Ansicht halten und den rechten Stick drücken öffnet dieses Menü.", "Hold View and click the right stick to open this menu." },
    { "m_ctrlmode", "Steuerung beim Spielbeginn ansagen", "Announce controls when play begins" },
    { "h_ctrlmode", "Hält das Spiel zu Beginn an und sagt die Tastenbelegung. Weiter mit jeder Taste.", "Holds the game at the beginning and says the button assignment. Any key continues." },
    { "ctrl_first", "beim ersten Mal", "the first time" },
    { "ctrl_every", "bei jedem Start", "at every start" },
    { "m_controls", "Steuerung ansagen", "Announce controls" },
    { "h_controls", "Sagt die Tastenbelegung des Spiels und des Mods. Im Spiel auch mit F4.", "Says the button assignment of the game and the mod. In game also with F4." },
    { "m_verbose", "Ausführliches Protokoll", "Verbose log" },
    { "h_verbose", "Schreibt viele Einzelheiten für die Fehlersuche. Bitte einschalten, bevor du einen Fehler meldest.", "Writes many details for troubleshooting. Please switch it on before you report a problem." },
    { "m_ramlog", "Speicherprotokoll", "Memory log" },
    { "h_ramlog", "Schreibt Veränderungen im Speicher der Spielfigur mit. Nur für die Entwicklung nötig.", "Writes changes in the memory of the player character. Only needed for development." },
    { "ct_title", "Das Spiel ist angehalten. Steuerung.", "The game is paused. Controls." },
    { "ct_move", "Bewegen: Steuerkreuz oder linker Stick, hoch und runter wechselt die Linie.", "Move: D-pad or left stick, up and down change the line." },
    { "ct_attack", "Angriff", "Attack" },
    { "ct_jump", "Springen", "Jump" },
    { "ct_use", "Gegenstand oder Zauber benutzen", "Use item or spell" },
    { "ct_choose", "Gegenstand oder Zauber wählen", "Choose item or spell" },
    { "ct_or", " oder ", " or " },
    { "ct_none", "nicht belegt", "not assigned" },
    { "ct_pick", "Aufheben: auf dem Gegenstand Angriff drücken. Kisten zerschlägst du mit Angriff.", "Pick up: press Attack on the item. Break crates with Attack." },
    { "ct_l3", "Status: linken Stick drücken.", "Status: click the left stick." },
    { "ct_r3", "Umgebung: rechten Stick drücken.", "Surroundings: click the right stick." },
    { "ct_menu", "Mod-Menü: F11, oder Ansicht halten und rechten Stick drücken.", "Mod menu: F11, or hold View and click the right stick." },
    { "ct_menu_f11", "Mod-Menü: F11.", "Mod menu: F11." },
    { "ct_go", "Weiter mit jeder Taste, R3 wiederholt.", "Any button continues, R3 repeats." },
    { "ct_keys", "Tastatur: F2 liest das Menü neu, F3 wiederholt Auswahl oder Gespräch, F5 Status, F6 Tontest, F7 Tempo, F8 Umgebung, F9 letzte Ansage, F12 Markierung, Strg stoppt die Sprache.", "Keyboard: F2 reads the menu again, F3 repeats selection or dialogue, F5 status, F6 tone test, F7 rate, F8 surroundings, F9 last announcement, F12 marker, Control stops speech." },
    { "tn_foeoff", "Gegner auf einer anderen Linie, hier weiter oben.", "Enemy on another line, here further up." },
    { "tn_foeline", "Gegner auf deiner Linie.", "Enemy on your line." },
    { "tn_foereach", "Gegner in Reichweite, zuschlagen.", "Enemy in reach, strike." },
    { "tn_ranged", "Gegner mit Fernangriff.", "Enemy with ranged attack." },
    { "tn_boss", "Boss.", "Boss." },
    { "tn_dead", "Gegner besiegt.", "Enemy defeated." },
    { "tn_clear", "Bereich frei.", "Area clear." },
    { "tn_shot", "Geschoss kommt auf dich zu.", "A shot is coming at you." },
    { "tn_item", "Gegenstand am Boden.", "Item on the ground." },
    { "tn_box", "Kiste oder Truhe.", "Crate or chest." },
    { "tn_pick", "Etwas aufgehoben.", "Picked something up." },
    { "tn_hurt", "Du nimmst Schaden.", "You take damage." },
    { "tn_heal", "Du wirst geheilt.", "You are healed." },
    { "tn_heart", "Wenig Lebensenergie.", "Low health." },
    { "tn_wall", "Hindernis.", "Obstacle." },
    { "tn_choice", "Auswahl gewechselt.", "Selection changed." },
    { "tn_click", "Blättern im Mod-Menü.", "Moving in the mod menu." },
    { "tn_open", "Mod-Menü geöffnet.", "Mod menu opened." },
    { "tn_mark", "Markierung gesetzt.", "Marker set." },
    { "tn_switch", "Anderes Spiel gewählt.", "Other game selected." },
    { "mainmenu_game", "%s. Ansicht-Taste wechselt zwischen Tower of Doom und Shadow over Mystara.", "%s. The View button switches between Tower of Doom and Shadow over Mystara." },
    { "charsel_start", "Charakterauswahl. Links und rechts wählen, A bestätigt.", "Character select. Left and right to choose, A to confirm." },
    { "charsel_tod", "Charakterauswahl. Richtung gedrückt halten, bis der nächste Name kommt. Oben Kämpfer und Kleriker, unten Elfe und Zwerg. A bestätigt.", "Character select. Hold a direction until the next name is spoken. Fighter and Cleric above, Elf and Dwarf below. A confirms." },
    { "sel_none", "Zwischen den Figuren.", "Between the figures." },
    { "sel_taken", "%s, schon vergeben", "%s, already taken" },
    { "sel_done", "%s gewählt.", "%s chosen." },
    { "secs_left", "Noch %d Sekunden.", "%d seconds left." },
    { "nm_hint", "Mit den Richtungen Buchstaben wählen, A setzt, B löscht. Ohne eigenen Namen weiter: einmal hoch, einmal links, dann A.", "Directions choose letters, A sets, B deletes. To go on without a name: up once, left once, then A." },
    { "nm_sym", "Sonderzeichen %d", "Symbol %d" },
    { "nm_space", "Leerzeichen", "Space" },
    { "nm_set", "%s gesetzt", "%s set" },
    { "nm_full", "%s gesetzt, Name ist voll. Jetzt Fertig wählen.", "%s set, the name is full. Now choose Done." },
    { "nm_deleted", "Gelöscht", "Deleted" },
    { "nm_del", "Löschen", "Delete" },
    { "nm_end", "Fertig, A bestätigt", "Done, A confirms" },
    { "nm_done", "Dein Name: %s", "Your name: %s" },
    { "charsel_done", "Bestätigt.", "Confirmed." },
    { "charsel_player", "Spieler %d: %s", "Player %d: %s" },
    { "challenge_done", "Herausforderung geschafft: %s", "Challenge completed: %s" },
    { "scr_pauseMenu", "Pause", "Pause" },
    { "status_noplayers", "Noch kein Spieler im Spiel.", "No player in the game yet." },
    { "status_noarcade", "Kein Arcade-Spiel aktiv.", "No arcade game running." },
    { "arcade_off", "Die Hilfen im Arcade-Spiel wurden nach mehreren Fehlern abgeschaltet.", "The arcade helps were switched off after several errors." },
    { "choice_text", "%c: %s", "%c: %s" },
    { "choice_n", "Auswahl %d", "Choice %d" },
    { "choice_hint", "Mit der Richtung wählen, Angriff bestätigt.", "Choose with the direction, Attack confirms." },
    { "no_dialog", "Noch kein Text.", "No text yet." },
    { "spell_level", "Zauber Stufe %d", "Spell level %d" },
    { "inv_unknown", "Gegenstand", "Item" },
    { "inv_empty", "nichts", "nothing" },
    { "inv_got", "%s, jetzt %d", "%s, now %d" },
    { "inv_now", "jetzt %d", "now %d" },
    { "inv_used", "%s benutzt, noch %d", "%s used, %d left" },
    { "inv_last", "%s benutzt, keins mehr", "%s used, none left" },
    { "inv_hint", "%s benutzt es.", "%s uses it." },
    { "took", "%s eingesammelt", "%s collected" },
    { "took_use", "%s wählt, %s benutzt.", "%s selects, %s uses." },
    { "sign", "Auf dem Schild steht: %s", "The sign says: %s" },
    { "pl_here", "direkt bei dir", "right by you" },
    { "pl_right", "rechts", "right" },
    { "pl_left", "links", "left" },
    { "pl_reach", "in Reichweite", "in reach" },
    { "pl_near", "nah", "near" },
    { "pl_mid", "mittel", "medium" },
    { "pl_far", "weit", "far" },
    { "pl_line", "auf deiner Linie", "on your line" },
    { "pl_back", "weiter oben", "further up" },
    { "pl_front", "weiter unten", "further down" },
    { "pl_air", "in der Luft", "in the air" },
    { "grp_right", "Rechts: ", "Right: " },
    { "grp_left", "Links: ", "Left: " },
    { "boss_new", "Boss: %s, %s", "Boss: %s, %s" },
    { "boss_hp", "%s noch %d Prozent", "%s %d percent left" },
    { "area_clear", "Bereich frei.", "Area clear." },
    { "at_item", "%s. Angriff zum Aufheben.", "%s. Attack to pick up." },
    { "at_box", "%s in Reichweite.", "%s in reach." },
    { "at_box_tod", "In Reichweite: %s. Angriff öffnet.", "In reach: %s. Attack opens it." },
    { "at_box_lock", "In Reichweite: %s.", "In reach: %s." },
    { "box_trap", "Danach kurz weggehen, es kann eine Falle auslösen.", "Then step away for a moment, a trap may go off." },
    { "at_sign", "%s. Kurz stehen bleiben, Angriff zum Lesen.", "%s. Stand still for a moment, Attack to read." },
    { "hp", "Energie %d Prozent", "Health %d percent" },
    { "defeated", "Du bist besiegt.", "You are defeated." },
    { "continue_now", "Zum Weiterspielen jetzt Start drücken.", "Press Start now to continue." },
    { "back_in", "Du bist wieder im Spiel.", "You are back in the game." },
    { "level_new", "Neue Stufe erreicht.", "New level reached." },
    { "level_up", "Stufe %d erreicht.", "Level %d reached." },
    { "silver_got", "%d Silber, zusammen %d", "%d silver, %d in total" },
    { "silver_left", "Noch %d Silber", "%d silver left" },
    { "money_got", "%d Geld, zusammen %d", "%d money, %d in total" },
    { "money_left", "Noch %d Geld", "%d money left" },
    { "st_money", "Geld: %d.", "Money: %d." },
    { "shop", "Laden.", "Shop." },
    { "st_hp", "Energie %d Prozent, %d von %d.", "Health %d percent, %d of %d." },
    { "st_who", "%s, Stufe %d.", "%s, level %d." },
    { "st_inv", "Gewählt: %s.", "Selected: %s." },
    { "st_inv_n", "Gewählt: %s, %d.", "Selected: %s, %d." },
    { "st_keys", "Schlüssel: %d.", "Keys: %d." },
    { "st_silver", "Silber: %d.", "Silver: %d." },
    { "st_nofoe", "Kein Gegner.", "No enemy." },
    { "st_foe1", "%d Gegner: %s %s, %d Prozent.", "%d enemy: %s %s, %d percent." },
    { "st_foes", "%d Gegner. Nächster: %s %s, %d Prozent.", "%d enemies. Nearest: %s %s, %d percent." },
    { "around_none", "Nichts in der Nähe.", "Nothing around." },
    { 0, 0, 0 }
};

static int g_lastGameLang = -2;
static int g_resolved = -1;

int game_lang_index(void) {
    int* p = (int*)((uintptr_t)GAME_LANG_ADDR + ((uintptr_t)GetModuleHandleW(0) - 0x400000));
    int v;
    if (!mem_readable(p, 4)) return -1;
    v = *p;
    if (v < 0 || v > 4) return -1;
    return v;
}
const char* game_lang_suffix(void) {
    static const char* sfx[] = { "en", "fr", "it", "ge", "sp" };
    int i = game_lang_index();
    return i < 0 ? "en" : sfx[i];
}

/* Steam's per-game language from steamapps/appmanifest_229480.acf: 1 german, 0 other, -1 unknown */
static int g_manifestLang = -2;
static int manifest_lang(void) {
    WCHAR p[PATHMAX];
    HANDLE h;
    int i, n, slashes = 0;
    if (g_manifestLang != -2) return g_manifestLang;
    g_manifestLang = -1;
    wstr_cpy(p, PATHMAX, g_gameDir);
    n = wstr_len(p);
    /* gameDir = ...\steamapps\common\<game>\  -> go up two folders */
    for (i = n - 2; i >= 0; i--) if (p[i] == '\\') { slashes++; if (slashes == 2) { p[i + 1] = 0; break; } }
    if (slashes < 2) return -1;
    wstr_cat_a(p, PATHMAX, "appmanifest_229480.acf");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) {
        char buf[8192]; DWORD rd = 0;
        ReadFile(h, buf, sizeof buf - 1, &rd, 0);
        CloseHandle(h);
        buf[rd] = 0;
        {
            const char* l = str_ifind(buf, "\"language\"");
            if (l) g_manifestLang = str_ifind(l, "german") && str_ifind(l, "german") - l < 40 ? 1 : 0;
        }
    }
    logf_("Steam-Sprache laut Manifest: %d", g_manifestLang);
    return g_manifestLang;
}

int mod_lang(void) {
    if (S.ModLang == 1) return L_DE;
    if (S.ModLang == 2) return L_EN;
    if (g_resolved >= 0) return g_resolved;
    {
        int gl = game_lang_index();
        if (gl >= 0) return gl == 3 ? L_DE : L_EN;
        return manifest_lang() == 0 ? L_EN : L_DE;
    }
}

const char* T(const char* key) {
    int i;
    int de = mod_lang() == L_DE;
    for (i = 0; g_txt[i].k; i++) if (str_eq(g_txt[i].k, key)) return de ? g_txt[i].de : g_txt[i].en;
    return key;
}

void lang_tick(void) {
    static u32 last;
    int gl;
    u32 now = tick_ms();
    if (now - last < 500) return;
    last = now;
    gl = game_lang_index();
    if (gl != g_lastGameLang) {
        int old = mod_lang();
        g_resolved = gl == 3 ? L_DE : (gl < 0 ? (manifest_lang() == 0 ? L_EN : L_DE) : L_EN);
        if (g_lastGameLang != -2) {
            logf_("Spielsprache gewechselt: %d", gl);
        } else logf_("Spielsprache: %d (%s)", gl, game_lang_suffix());
        g_lastGameLang = gl;
        if (gl >= 0) sp_request_loc(game_lang_suffix());
        if (old != mod_lang() || S.ModLang == 0) {
            sp_apply_settings();
            if (g_lastGameLang >= 0 && old != mod_lang())
                sp_sayf(1, T("lang_changed"), mod_lang() == L_DE ? T("lang_de") : T("lang_en"));
        }
    }
}

void fmt_num1(char* out, int cap, double v) {
    char tmp[32];
    int i;
    fmt(tmp, sizeof tmp, v >= 10 || v <= -10 ? "%.0f" : "%.1f", v);
    if (mod_lang() == L_DE) for (i = 0; tmp[i]; i++) if (tmp[i] == '.') tmp[i] = ',';
    str_cpy(out, cap, tmp);
}
