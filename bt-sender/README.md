# RetroRadio Bluetooth-Sender (ESP32-PICO-D4)

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > [Bluetooth-Sender](../docs/Bluetooth-Sender.md) > Pico-Firmware

Firmware für einen M5Stamp Pico (ESP32-PICO-D4), der den Ton des RetroRadio an ein Bluetooth-Audiogerät sendet (A2DP: Kopfhörer, Lautsprecher, Soundbar). Der Pico hört am I2S-Ausgang des Displayboards mit und wird vom Radio über den vorhandenen I2C-Bus gesteuert. Am Displayboard belegt er keinen weiteren Anschluss.

Bauteile, Verdrahtung, Flashen und Bedienung stehen in der Anleitung [Bluetooth-Sender](../docs/Bluetooth-Sender.md). Diese Seite beschreibt Anschlüsse, Protokoll und Verhalten des Pico für alle, die die Firmware ändern oder prüfen möchten.

Firmwarestand: v2.5. Der Pico meldet `2.5`, das Radio stellt das „v“ davor. Lizenz: GPL-3.0 wie das Hauptprojekt, die Bibliothek ESP32-A2DP von Phil Schatzmann steht unter Apache-2.0 ([Lizenzen und Herkunft](../docs/LIZENZEN.md)).

## Anschlüsse

| Pico | Displayboard | Funktion |
|---|---|---|
| 5V, GND | Regler U5, Eingang IN, und GND | Versorgung 5 V, der Pico hat einen eigenen Wandler auf 3,3 V |
| G21 | UART2 RXD / GPIO44 | I2S-Bittakt (BCLK), Eingang mit Pull-down |
| G22 | Sensor AD / GPIO6 | I2S-Wortauswahl (WS), Eingang mit Pull-down |
| G25 | UART2 TXD / GPIO43 | I2S-Daten, Eingang mit Pull-down |
| G32, Lötpunkt unten | I2C SDA / GPIO8 | I2C-Slave mit der Adresse `0x42` |
| G33, Lötpunkt unten | I2C SCL / GPIO9 | I2C-Slave, der Pico dehnt den Takt nicht |
| G1, G3, G0, EN | - | Programmieradapter: UART0 mit 115200 Baud für Flashen, Log und Befehle |
| G26 | - | S/PDIF-Ausgang für einen TOSLINK-Sender, am RetroRadio nicht angeschlossen |
| G18, G19 | - | Frei lassen, der Pico richtet dort den I2C-Slave ein, bevor er ihn auf G32 und G33 legt |

- Alle Signale haben 3,3 V. Die Spannungswahl der I2C-Buchse am Displayboard bleibt auf 3V3, die Pull-ups von SDA und SCL liegen am Displayboard und an der RTC.
- 3V3 des Pico bleibt frei. Der Pico wird entweder über 5V oder über den Programmieradapter versorgt, nie über beides.
- Der Pico darf nie stromlos am Bus des laufenden Radios hängen. Ein stromloser ESP32 kann SDA und SCL herunterziehen, dann fallen Touch und Uhr aus.
- Der UART-Schalter des Displayboards steht auf UART2, sonst liegen BCLK und DATA nicht an der UART2-Buchse.

## Ton

- I2S als Slave im Philips-Format, 32-Bit-Slots in Stereo mit dem 16-Bit-Ton oben. Der Pico folgt den Raten des Radios von 8.000 bis 96.000 Hz.
- Die A2DP-Quelle verlangt 44,1 kHz. Der Pico rechnet die Quellrate mit einem Polyphasenfilter um und gleicht die Drift zwischen dem Takt des Radios und dem eigenen Takt aus. Zwischen I2S-Empfang und Bluetooth liegt ein Ringpuffer mit 4.096 Frames, gehalten wird er auf halber Füllung.
- Die Rate nennt das Radio mit `RATE`. Zusätzlich misst der Pico sie selbst und übernimmt die Messung, wenn sie bis auf 1 % einer der üblichen Raten entspricht.
- Die Bitrate richtet sich nach der Paketgröße des Geräts. Dafür leitet `-Wl,--wrap` in `platformio.ini` die Einrichtung der SBC-Kodierung in Bluedroid über `src/main.cpp`, die Bibliothek bleibt unverändert.

## Strecke zum Radio

Befehle und Antworten laufen als Textzeilen über I2C. Den Aufbau beschreibt `include/BtBusLink.h`. Die Datei steht gleich auch in `include/` des Radios, beide müssen übereinstimmen.

- **Pico -> Radio:** Der Pico hält immer einen Block von 32 Byte bereit: Kennung, Sitzung, Folgenummer, Länge, bis zu 26 Datenbytes, CRC-16. Ohne neue Daten liest das Radio nur die ersten 6 Byte. Ein Datenblock bleibt liegen, bis das Radio ihn quittiert. Ein ungültiger Block wird erneut gelesen.
- **Radio -> Pico:** Befehle bis 27 Zeichen und Quittungen, beide mit CRC-16. Einen Befehl mit falscher Prüfsumme verwirft der Pico, das Radio wiederholt ihn ohne Antwort nach 1,5 s.
- **Abfragetakt:** Das Radio fragt alle 50 ms ab, bei ausgeschaltetem Display alle 500 ms. Dann ist der Ton schon stumm geschaltet.
- **Stummschaltung:** Der Pico gibt den Ton nur auf `STUMM AUS` frei und ist nach jeder Verbindung wieder stumm. Fragt das Radio 300 ms lang nicht ab, etwa beim Flashen oder bei einem Neustart, schaltet er ebenfalls stumm. Beginnt das Radio danach mit `HALLO`, entscheidet es selbst über den Ton. Fragt es 500 ms lang ohne `HALLO` weiter ab, war es nur aufgehalten, dann gibt der Pico den Ton wieder frei.
- **Rate:** Das Radio schickt seine I2S-Rate als `RATE` bei jeder Änderung, auch ohne Wiedergabe. Nach dem Start eines Stroms schickt es `STUMM AUS` erst mit dem ersten Tonblock, dann gilt schon die richtige Rate.
- **Zähler:** Alle 10 s schickt das Radio seine Zähler der Strecke als `RADIO <gelesen> <doppelt> <Prüfsumme falsch> <Busfehler> <ohne Antwort>`. So stehen sie im Log am Programmieradapter, ohne den USB-Anschluss des Radios zu öffnen.
- **Bus:** Der Pico darf vor oder nach dem Radio starten. Er richtet den Slave an den freien Pins G18 und G19 ein und legt ihn dann auf G32 und G33. Liegt eine Leitung 200 ms lang auf Low, ist das Radio aus oder der Bus blockiert. Der Pico nimmt seinen Slave dann vom Bus und richtet ihn neu ein, sobald die Pegel zurück sind. Scheitert die Einrichtung, versucht er es alle 250 ms erneut. Fragt ein Radio, das schon abgefragt hat, 6 s lang nicht mehr ab, richtet er den Slave vorsorglich neu ein.

## Befehle

Dieselben Befehle kommen vom Radio über I2C und vom Programmieradapter über UART0. Über UART0 schickst Du eine Zeile in Großbuchstaben mit Enter, die Antwort steht als `ANTWORT ...` im Log.

| Befehl | Antwort | Wirkung |
|---|---|---|
| `HALLO` | `HALLO STAND=<Stand>` | Firmwarestand, beginnt eine neue Sitzung des Radios |
| `STATUS` | `STATUS <Zustand> <Adresse> <Name>` | Zustand `STILL`, `SUCHT`, `VERBINDET` oder `VERBUNDEN` und das Gerät |
| `SUCHE` | `SUCHE LAEUFT` | Sucht rund 9 s nach Audiogeräten |
| `VERBINDE <Adresse>` | `VERBINDE LAEUFT` | Verbindet und speichert das Gerät |
| `TRENNE` | `TRENNE OK` | Trennt, das Gerät bleibt gespeichert |
| `VERGISS` | `VERGISS OK` | Trennt und löscht das gespeicherte Gerät samt Kopplung |
| `TESTTON` | `TESTTON LAEUFT` | 3 s Testton an das verbundene Gerät |
| `STUMM AN`, `STUMM AUS` | dieselbe Zeile | Ton aus- und einblenden |
| `RATE <Hz>` | `RATE <Hz>` | Quellrate des Radios |
| `LAUTSTAERKE <0..127>` | `LAUTSTAERKE <Wert>` | Lautstärke des Geräts, wird mit dem Gerät gespeichert |
| `RADIO ...` | `RADIO OK` | Zähler des Radios für das Log |

Ohne Auftrag meldet der Pico:

| Zeile | Bedeutung |
|---|---|
| `TREFFER <Adresse> <Empfang> <Name>` | Ein Gerät, das die Suche gefunden hat |
| `SUCHE ENDE <Anzahl>` | Die Suche ist beendet |
| `VERBUNDEN <Adresse> <Name>` | Die Verbindung steht |
| `GETRENNT <Adresse>` | Die Verbindung ist beendet oder kam nicht zustande |
| `KOPFHOERER <0..127>` | Lautstärke des Geräts nach dem Verbinden oder nach einem Druck auf seine Tasten. Die Zeile heißt für jedes Gerät so |

Fehler kommen als `FEHLER <Kennung>`: `BELEGT` (Suche, Verbindung oder Löschen läuft gerade), `ADRESSE`, `NICHT_VERBUNDEN`, `RATE`, `LAUTSTAERKE`, `SPEICHER` und `UNBEKANNT`. Der UKW-Teil der Firmware ist am RetroRadio stillgelegt, weil G32 und G33 am Bus des Radios liegen. `UKW` meldet deshalb `FEHLT`, die Befehle zum Einstellen von UKW und RDS beantwortet der Pico mit `FEHLER KEIN_UKW`.

Zur Fehlersuche gibt es über UART0 weitere Befehle:

| Befehl | Wirkung |
|---|---|
| `UNTERBRECHUNGEN` | Loggt die letzten 64 Unterbrechungen des Tons seit dem Start mit Art, Füllstand, Pausen, Empfangsstärke und Rate |
| `BUS` | Hört 2 s lang am I2C-Bus mit, ohne ihn zu treiben, und meldet Flanken, angesprochene Adressen und ob SDA und SCL richtig angeschlossen sind. Der Ton kann dabei aussetzen |
| `BUS LANG` | Dasselbe 20 s lang, etwa über einen Neustart des Radios |
| `BUS NEU` | Richtet den Slave 200-mal am laufenden Bus neu ein und zählt die Fehlschläge. Das Radio verliert den Pico dabei kurz |
| `BITRATE <kbit/s>` | Feste Obergrenze der Bitrate ab der nächsten Verbindung, bis zum Neustart. `0` wählt sie wieder passend zur Paketgröße |
| `ZAEHLEN`, `ERGEBNIS` | Zählt die Flanken an G21, G22 und G25 und meldet sie, zum Prüfen der I2S-Leitungen |

## Verhalten

- Gegenüber Kopfhörern und Lautsprechern heißt der Pico `RetroRadio` mit den letzten sechs Stellen seiner Adresse, so lassen sich mehrere Sender unterscheiden.
- Nach dem Start wartet der Pico 15 s lang, ob sich das gespeicherte Gerät von selbst meldet, und ruft es dann bis zu dreimal im Abstand von 5 s an. Andere Geräte weist er ab. Während er ein Gerät anwählt, nimmt er nur dieses an.
- Nach `TRENNE` oder `VERGISS` ist der Pico nicht mehr ansprechbar und weist jede Verbindung ab, auch eine, die ein eben abgebrochener Versuch erst danach herstellt. Das gilt bis zum nächsten `VERBINDE` oder Neustart des Pico.
- Jede Verbindung beginnt stumm, bis das Radio `STUMM AUS` schickt.
- Der NVS-Speicher hält Kopplungsschlüssel, die Adresse des zuletzt verbundenen Geräts und dessen Lautstärke. Ohne gespeicherten Wert beginnt die Lautstärke bei 38 von 127.

## Log auf UART0

Am Programmieradapter schreibt der Pico mit 115200 Baud mit. Die erste Zeile beginnt mit `START RetroRadio Bluetooth-Sender` und nennt den Stand. Danach folgen alle 10 s diese Zeilen:

- `AUDIO`: Quellrate, gemessene Rate, Füllstand des Ringpuffers, Korrektur der Drift, Unterläufe, Pegel und `Stumm`.
- `FUNK`: abgeholte Frames und Tonpakete je Sekunde, längste Pause, Empfangsstärke und Paketgröße. Unter 44.000 Frames je Sekunde fehlt dem Gerät Ton.
- `I2C`: Lesezugriffe des Radios, längster Abstand zweier Lesezugriffe, nachgeladene Blöcke, verworfene Rahmen und Zeilen.
- `BETRIEB`: Laufzeit, Zustand, freier Speicher und Stack der Tasks, einmal je Minute.

Befehle und Antworten stehen als `I2C <-`, `UART <-` und `ANTWORT` im Log.

## Bauen und flashen

Gebaut wird aus dem Hauptordner des Projekts:

```bash
pio run -d bt-sender
```

```bash
pio run -d bt-sender -t upload --upload-port /dev/ttyACM0
```

```bash
pio device monitor -d bt-sender --port /dev/ttyACM0
```

Den Anschluss durch den tatsächlich angezeigten ersetzen (`pio device list`). Wer immer denselben Adapter benutzt, trägt ihn als `upload_port` und `monitor_port` in `bt-sender/platformio_lokal.ini` ein, die Datei ist nicht versioniert. Der Anschluss gehört zum Adapter und sagt nichts über den Pico darauf: Wer mehrere Picos hat, liest vor dem Flashen mit `esptool` und dem Befehl `flash-id` die MAC-Adresse.

Zum Stand im Log und in `HALLO` hängt `git_stand.py` ein „+“ und den Git-Commit des Builds an, dahinter „m“, wenn im Ordner `bt-sender` nicht committete Änderungen liegen.

## Dateien

- `src/main.cpp`: Steuerung, Befehle, I2S-Empfang, I2C-Slave, Bluetooth.
- `include/BtAudio.h`: Ratenumrechnung, Driftausgleich, Ringpuffer, Ausgabestufe, S/PDIF-Kodierung.
- `include/BtBusLink.h`: Strecke zum Radio, gleich in dessen `include/`.
- `include/BusListener.h`: Auswertung des mitgelesenen I2C-Verkehrs für `BUS`.
- `include/BtFm.h`: Treiber des UKW-Modulators, am RetroRadio stillgelegt.
- `platformio.ini`, `git_stand.py`: Build.
