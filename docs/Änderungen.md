# Änderungen

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > Änderungen

## v26.12.7

### Neu

- **Bluetooth:** Mit einem zusätzlichen M5Stamp Pico als [Bluetooth-Sender](Bluetooth-Sender.md) spielt das Radio über Bluetooth-Kopfhörer und -Lautsprecher. Der Pico hört am I2S-Ausgang mit und wird über den vorhandenen I2C-Bus gesteuert, am Displayboard belegt er keinen weiteren Anschluss. Seine Firmware liegt im Unterordner [`bt-sender`](../bt-sender/README.md) und wird mit PlatformIO übertragen.
- **Einstellungen -> Bluetooth:** Die neue Seite sucht Geräte, koppelt, verbindet, trennt und vergisst sie. Ohne Pico zeigt sie **Kein Bluetooth-Sender gefunden**, sonst ändert sich am Radio nichts.
- **Lautstärke über Bluetooth:** Bei verbundenem Gerät regelt jeder Lautstärkeregler des Radios das Bluetooth-Gerät, Tasten am Gerät bewegen den Regler mit. Die eingebauten Lautsprecher schweigen so lange. Nach dem Trennen ist das Radio stumm geschaltet.
- **WAV-Dateien:** Die Dateiauswahl des SD-Players und die der Tagesansicht zeigen auch WAV-Dateien. Format und Bitrate stehen wie bei den anderen Formaten in der Anzeige.
- **Verdrahtungsplan für jede Ausbaustufe:** Der [Verdrahtungsplan](hardware/pläne/RetroRadio-Verdrahtungsplan.pdf) hat acht Blätter. Blatt 1 zeigt den Vollausbau mit Lautsprechern, Line-Out und Bluetooth-Sender, Blatt 2 die Lötpunkte und Einzelheiten. Die Blätter 3 bis 8 zeigen die übrigen sechs Ausbaustufen, jede nur mit den Modulen, die sie braucht. Oben rechts zeigen Häkchen, welche Ausgänge das Blatt enthält.

### Geändert

- **Audio-Ausbauvarianten:** Die Tabellen in [Aufbau](Aufbau.md#audio-ausbauvarianten) und [Bauteile](Bauteile.md) haben sieben Zeilen, eine je Kombination aus Lautsprechern, Line-Out und Bluetooth, mit den benötigten Teilen und dem Link auf ihr Blatt.
- **Audiobibliothek:** [audio-lite v0.3.0](https://github.com/DIYLAB-DE/audio-lite/tree/v0.3.0) lädt Dateien von der SD-Karte im Hintergrund in Blöcken von 32 KB nach.
- **Start:** Beim Einschalten prüft das Radio, ob Hintergrundbeleuchtung, Display und Touch richtig eingerichtet sind, und wiederholt das bei Bedarf bis zu fünfmal.
- **Fehlerhilfe:** Bleibt der Bildschirm beim Einschalten dunkel, nennt die [Fehlerhilfe](Fehlerhilfe.md) RESET und eine kräftigere Stromversorgung.

### Behoben

- **WAV mit 96 kHz:** Solche Dateien stockten im SD-Player hörbar. Sie spielen jetzt durchgehend, auch nach einem Sprung, einer Pause und einem Titelwechsel.
- **Stoppen aus der Pause:** Wird eine Datei im SD-Player aus der Pause heraus gestoppt oder gewechselt, schließt die Audiobibliothek sie jetzt. Vorher blieb sie offen, nach vielen solchen Wechseln ließ sich keine Datei mehr öffnen. Am RetroRadio wurde das nicht beobachtet.

### Bekannt und offen

Das Displaybild kann weiterhin kurz seitlich zucken. Diese Version enthält keine nachgewiesene Behebung. Mit eingebautem Bluetooth-Sender blieb der Bildschirm am Testgerät zweimal beim ersten Einschalten nach langer Pause dunkel, beide Male an einer USB-2.0-Buchse des Rechners. Ein Druck auf RESET half sofort, an einer USB-C-Buchse mit kurzem Kabel startete es ohne Befund. Vermutet wird eine zu schwache Stromversorgung beim Einschalten, nachgewiesen ist das nicht. Die 16-MB-Boardvariante, der Web-Flasher mit Edge und Opera unter Windows und die Erstinstallation unter macOS sind noch nicht praktisch geprüft.

## v26.12.2

### Neu

- **Web-Flasher:** Die fertige Firmware lässt sich unter [diylab-de.github.io/RetroRadio](https://diylab-de.github.io/RetroRadio/) direkt aus dem Browser auf das Board übertragen, zur Erstinstallation und für Updates, ohne PlatformIO. Die Seite erkennt 8 MB und 16 MB Flash selbst. Bei einem Update bleiben Einstellungen und Sender erhalten.
- **Serielle Protokollausgabe:** Bei eingeschalteter Ausgabe über USB erscheinen die Meldungen `slow stream` und `Stream lost` als Zeilen mit `[audio] Info:`. Sie zeigen, wann ein Sender zu langsam liefert oder die Verbindung abreißt.

### Geändert

- **Werksliste, neue Adressen:** Radio Paradiso Berlin, JazzRadio 106.8, Flux 90s und Flux BoomFM. Unter Flux BoomFM spielt jetzt der Kanal BoomFM Classics.
- **Werksliste, neue Belegung:** Rasta Radio und Berlin Bohème gibt es beim Sender nicht mehr. An ihre Stelle treten Flux 2000er auf Platz 44 direkt hinter Flux 90s und Indie Disco auf Platz 56. Die Kanäle von Flux Klubradio bis Yoga Sounds rücken um einen Platz nach hinten.
- **Gespeicherte Senderliste:** Sie bleibt bei einem Update unverändert. Die neue Werksliste gilt erst nach **Reset** der Senderliste in der Weboberfläche oder nach den Werkseinstellungen. Einzelne Adressen lassen sich dort auch über **Bearbeiten** von Hand eintragen.

### Behoben

- **Bildschirmtastatur:** Es fehlten Zeichen. Deutsch gibt es jetzt das Anführungszeichen `"` (Umschalt und 2), Englisch `/`, `?`, `#`, `|`, `<` und `>`. Damit lassen sich in beiden Sprachen alle druckbaren ASCII-Zeichen eingeben, etwa in einem WLAN-Passwort.
- **Goniometer:** Nach Pause, Stopp oder Senderwechsel bleibt kein roter Rest im rechten äußeren Pegelquadrat stehen.
- **Dateimanager im Browser:** Ein Ordner lässt sich nicht mehr in sich selbst umbenennen, etwa `Musik` nach `Musik/alt`. Es erscheint die Meldung „Ein Ordner kann nicht in sich selbst verschoben werden“, der Ordner bleibt erhalten.
- **Senderwechsel im Browser:** Die beiden Pfeile überspringen leere Senderplätze. Zuvor sprang das Radio von einem leeren Platz an den Anfang der Liste. Am ersten und letzten belegten Sender passiert nichts.

### Bekannt und offen

Das Displaybild kann weiterhin kurz seitlich zucken. Diese Version enthält keine nachgewiesene Behebung. Eine Meldung zu einzelnen hängenden Sendern nach dem Update auf v26.11.24 ließ sich nicht nachstellen, die neuen Protokollzeilen sollen die Ursache eingrenzen. Die fünf Kanäle von Radio Paradise auf den Plätzen 34 bis 38 lehnen Verbindungen zeitweise ab, wenn der Sender seine Hörergrenze erreicht hat. Beim Umbenennen über FTP gibt es die Prüfung auf Ordner in sich selbst nicht. Die 16-MB-Boardvariante und vollständige Erstinstallationen unter Windows und macOS sind noch nicht praktisch geprüft.

## v26.11.24

### Geändert

- **Radio und SD-Player:** Ein kurzer Tipp auf das Haus beendet die Wiedergabe und öffnet das Hauptmenü. Halten ab 0,8 Sekunden öffnet den Sleep-Timer. Das anschließende Loslassen löst keinen weiteren Menüwechsel aus.
- **Audiobibliothek:** RetroRadio verwendet audio-lite v0.2.0. PlatformIO bezieht diese feste Version beim Bauen automatisch. Git wird auch bei einem als ZIP heruntergeladenen Projekt benötigt.

### Behoben

- **Weboberfläche:** Nach einem Neustart wartet die Seite auf eine gültige Antwort des Radios. Bei fehlender Verbindung erscheint ein Hinweis. Abgelehnte Neustartaufträge werden als Fehler angezeigt.
- **Sender und SD-Dateien im Browser:** Nach einer Wiederverbindung werden die Listen erneut geladen. Fehlgeschlagene Abrufe werden wiederholt, verspätete Antworten einer vorherigen Verbindung überschreiben die Listen nicht.
- **Sprachwahl:** Ein Speicherfehler wird angezeigt und löst keinen Neustart aus.
- **Werkseinstellungen am Gerät:** WLAN-Profile, persönliche PIN, Postleitzahl und Nachrichtenauswahl werden ebenfalls zurückgesetzt.
- **SD-Wiedergabe:** audio-lite enthält die Korrektur für das Springen innerhalb nativer FLAC-Dateien.

### Bekannt und offen

Das Displaybild kann weiterhin kurz seitlich zucken. Diese Version enthält keine nachgewiesene Behebung. Die 16-MB-Boardvariante und vollständige Erstinstallationen unter Windows und macOS sind noch nicht praktisch geprüft.

Frühere Veröffentlichungen stehen unter [GitHub-Releases](https://github.com/DIYLAB-DE/RetroRadio/releases). Die EM34-Korrektur ist bereits Bestandteil von v26.11.12.

[Gerätebedienung](Bedienung.md) | [Weboberfläche](Weboberfläche.md) | [Erstinstallation](RetroRadio-Ersteinrichtung.md)

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > Änderungen
