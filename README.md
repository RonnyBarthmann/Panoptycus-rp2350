# Panoptycus ASCII (bare-metal)
Neu gedachte Terminal-Version von [Panoptycus](https://github.com/RonnyBarthmann/Panoptycus): eine Datei (`panoptycus.c`), keine Abhängigkeiten, nur stdin/stdout.

    make            # Linux, statisch  -> build/linux/panoptycus
    make rp2350     # Pico 2 / 2 W      -> build/rp2350/panoptycus.uf2 (USB-CDC)
    make rp2350 PICO_BOARD=pico2

- Terminalgröße per `ESC[6n` (und Mode 2048 / SIGWINCH), min. 100x32, max. 320x100 (`-DMAX_COLS/-DMAX_ROWS`).
- Zu klein -> Vollbild-Banner. Spielstand nur im RAM, Einstellungen per `-DCFG_*` (siehe Quelltext oben).
- Kleine Chips: `make rp2350 CFLAGS_EXTRA="-DNHERO=4 -DMAX_COLS=200 -DMAX_ROWS=60"`; echte UART: `-DCFG_FPS=4`.
- Hilfe im Spiel: `?`

## Savegame (optional, Standard: aus)
- Einstellungen -> "Spielstand speichern": deaktiviert / jede Minute ... / einmal pro Tag (`-DCFG_SAVE_INTERVAL=<Index>` als Vorgabe). Standard ist **deaktiviert**: dann wird nie in den Flash geschrieben.
- Ringspeicher aus 4-KB-Sektoren **hinter** dem Programm (`__flash_binary_end` bis Flash-Ende). Jedes Savegame: Magic, Laufnummer (sequence_id), Länge, CRC32. Beim Start wird das gültige mit der höchsten Nummer geladen (bei defektem Slot: Fallback auf das vorherige). Am Ende wird wieder vorn begonnen.
- Auf "deaktiviert" schalten schreibt ein Leer-Savegame ("dont save"): der nächste Start lädt nichts und läuft mit deaktiviertem Speichern, wie frisch geflasht.
- Pico: Schreiben über `flash_safe_execute()` (Interrupts aus, Core 1 pausiert, Code im RAM). Hinweis: ein neu geflashtes UF2 löscht nur den Programmbereich; alte Savegames dahinter können bleiben.
- Linux: Datei `panoptycus-flash.bin` (4 MB, wird beim ersten Schreiben angelegt, Erase=0xFF / Program=AND wie echter NOR-Flash). `-DSAVE_FILE=...`, `-DSIM_PROGRAM_BYTES=...`.
- Tests: `make test` (Ring, Wrap, Torn-Write, Leer-Savegame, Schutz des Programmbereichs).

## Auto-weiter
Taste `n` (Heldenansicht und Reiter "Helden"): automatisch zur nächsten Karte wechseln an/aus pro Held. Stirbt ein Held, wird Auto-weiter für ihn abgeschaltet (wie im Original).
