# Bluetooth-Sender

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > Bluetooth-Sender

Der ESP32-S3 des Displayboards hat kein klassisches Bluetooth. Kopfhörer und Lautsprecher brauchen für Musik aber das Audioprofil A2DP. Diese Aufgabe übernimmt ein kleiner zusätzlicher ESP32, ein **M5Stamp Pico**. Er hört am I2S-Ausgang des Displayboards mit, an dem auch DAC und Verstärker hängen, und sendet den Ton an das Bluetooth-Gerät. Gesteuert wird er über den vorhandenen I2C-Bus, an dem schon Touch und RTC hängen. Am Displayboard belegt er keinen weiteren Anschluss.

Bedient wird alles am Radio unter **Einstellungen -> Bluetooth**. Ohne Pico zeigt die Seite **Kein Bluetooth-Sender gefunden**, sonst ändert sich am Radio nichts. Die Firmware des Pico liegt im Unterordner [`bt-sender`](../bt-sender/README.md), dort stehen auch Protokoll und Verhalten im Einzelnen.

## Bauteile

| Bauteil | Zweck |
| --- | --- |
| [M5Stamp Pico DIY Kit](https://docs.m5stack.com/en/core/stamp_pico_diy_kit), K051-B | Der Pico mit ESP32-PICO-D4, Stiftleisten und dem Programmieradapter [ESP32 Downloader](https://docs.m5stack.com/en/accessory/esp32_downloader_kit) |
| Buchsenleiste 1 x 4, Raster 2,54 mm | Steckt auf G21, G22, G25 und 5V an der langen Reihe des Pico |
| Kabel mit Dupont-Buchsen | I2S-Leitungen vom Displayboard und 5 V vom Regler U5 |
| Grove-Kabel | I2C von der freien Buchse P1 der RTC zum Pico, ohne die Ader für 5V/VCC |
| USB-Datenkabel | Rechner zum Programmieradapter, ein reines Ladekabel reicht nicht |

Wer mehrere Sender baut, bekommt fünf Stamp Pico im Beutel als C050-B. Ein Programmieradapter ist dort nicht dabei, einer aus einem DIY Kit oder ein einzelnes [ESP32 Downloader Kit](https://docs.m5stack.com/en/accessory/esp32_downloader_kit) reicht für alle.

## Verdrahtung

[![Anschlussplan des Bluetooth-Senders](hardware/pläne/RetroRadio-Bluetooth-Sender.png)](hardware/pläne/RetroRadio-Bluetooth-Sender.png)

| Pico mit Steckern | Eingebauter Pico |
| --- | --- |
| [![Pico mit Steckern](bilder/aufbau/20261205_194045-klein.jpg)](bilder/aufbau/20261205_194045.jpg) | [![Eingebauter Pico](bilder/aufbau/20261207_210451-klein.jpg)](bilder/aufbau/20261207_210451.jpg) |

Die Aderfarben auf den Fotos sind beliebig gewählt, maßgeblich ist die folgende Tabelle. Im eingebauten Zustand sitzt der Pico oben auf der Rückseite, das ESP32-S3-Modul mit der WLAN-Antenne liegt unten links.

| Signal | Displayboard | Pico |
| --- | --- | --- |
| BCLK | UART2 RXD / GPIO44 | G21 |
| WS | Sensor AD / GPIO6 | G22 |
| DATA | UART2 TXD / GPIO43 | G25 |
| SDA | I2C SDA / GPIO8, über die RTC | G32, Lötpunkt unten |
| SCL | I2C SCL / GPIO9, über die RTC | G33, Lötpunkt unten |
| 5 V | Regler U5, Eingang IN | 5V |
| GND | GND, über die RTC | GND, Lötpunkt unten |

- Die 5 V kommen vom selben Punkt wie bei den Audio-Modulen, dem Eingang IN des Reglers U5 ([Gemeinsamer I2S-Anschluss](Aufbau.md#gemeinsamer-i2s-anschluss)).
- G21, G22, G25 und 5V liegen an der langen Reihe nebeneinander. **DATA liegt direkt neben 5V.** Ein verdreht gesteckter Anschluss legt 5 V an einen Signalpin und beschädigt den Pico.
- Alle Signale haben 3,3 V. Der Jumper **I2C** am Displayboard bleibt auf **3V3**. An seiner Spannung hängen auch die Pull-ups von SDA und SCL, auf 5 V lägen die Eingänge von Pico und ESP32-S3 deutlich über 3,3 V.
- Der UART-Schalter des Displayboards steht auf **UART2**, sonst liegen BCLK und DATA nicht an der UART2-Buchse.
- 3V3 des Pico bleibt frei. Der Pico wird entweder über 5V oder über den Programmieradapter versorgt, nie über beides.
- **Der Pico darf nie stromlos am Bus des laufenden Radios hängen.** Ein stromloser Pico kann SDA und SCL herunterziehen, dann fallen Touch und Uhr aus. Mit den 5 V von U5 starten Radio und Pico gemeinsam.
- Den Pico so weit weg vom ESP32-S3-Modul legen, wie es die Kabel erlauben. Dort sitzt die WLAN-Antenne.
- Gesteckt und gelötet wird nur bei ausgeschaltetem Radio.

### Grove-Kabel von der RTC zum Pico

Das vorhandene Kabel vom Displayboard zur RTC bleibt. Der Pico hängt an der freien Buchse P1 der RTC.

| RTC, Buchse P1 | Pico, Lötpunkte unten |
| --- | --- |
| GND | GND |
| VCC | **bleibt frei, Ader herausziehen** |
| SDA | G32 |
| SCL | G33 |

[![Kabel vom Pico zur RTC mit drei Adern](bilder/aufbau/20261205_195007-klein.jpg)](bilder/aufbau/20261205_195007.jpg)

- Die Ader an VCC bleibt auf Dauer weg. Mit ihr träfen die 5 V des Pico auf die 3,3 V von RTC und Displayboard.
- An P1 liegt ganz außen BAT, erst daneben beginnt die Buchse mit GND.
- Wie herum die Buchsen eingelötet sind, entscheidet über die Reihenfolge. Prüfe vor dem ersten Einschalten mit dem Durchgangsprüfer, bevor die 5-V-Leitung steckt: GND auf GND, SDA auf G32, SCL auf G33, die drei I2S-Leitungen auf G21, G22 und G25, kein Durchgang von VCC der RTC zu 5V des Pico und keiner zwischen 5V und GND oder G25 am Pico.

## Pico flashen

Der Pico bekommt seine Firmware aus dem Unterordner [`bt-sender`](../bt-sender/README.md) dieses Projekts. Am einfachsten flashst Du ihn, bevor Du ihn verdrahtest. PlatformIO und das Projekt richtest Du dafür wie in der [Erstinstallation](RetroRadio-Ersteinrichtung.md) ein.

1. Stecke den Programmieradapter auf die kurze Sechserreihe des Pico (3V3, G1, G3, EN, G0, GND) und verbinde ihn per USB-Datenkabel mit dem Rechner. Hängt der Pico schon am Radio, schalte das Radio vorher aus und ziehe die Buchsenleiste mit der 5-V-Leitung ab.
2. Öffne in VS Code über die Befehlspalette **PlatformIO: New Terminal** und zeige die seriellen Geräte an:

   ```text
   pio device list
   ```

   Der Adapter erscheint unter Linux etwa als `/dev/ttyACM0` oder `/dev/ttyUSB0`, unter Windows als `COM`-Anschluss und unter macOS als `/dev/cu.`-Anschluss.
3. Baue und übertrage die Firmware. **Ersetze den Anschluss durch den tatsächlich angezeigten.** Verwende hier nie den Anschluss des Radios.

   ```text
   pio run -d bt-sender -t upload --upload-port /dev/ttyACM0
   ```

4. Warte auf **SUCCESS**. Der Adapter schaltet den Pico selbst in den Download-Modus, ein Tastendruck ist nicht nötig. Eine gespeicherte Kopplung bleibt beim Flashen erhalten.
5. Ziehe den Adapter vom Pico ab. Hängt der Pico am Radio, stecke erst dann die Buchsenleiste mit der 5-V-Leitung wieder auf und schalte das Radio ein.

Wer die Startmeldungen sehen möchte, liest sie bei gestecktem Adapter mit `pio device monitor -d bt-sender --port /dev/ttyACM0` mit. Die erste Zeile beginnt mit `START RetroRadio Bluetooth-Sender` und nennt den Stand der Firmware.

## Koppeln und verbinden

Die Seite **Einstellungen -> Bluetooth** zeigt oben das gespeicherte Gerät mit seinem Zustand: **verbunden**, **wird verbunden ...**, **nicht verbunden** oder **nicht erreichbar, ist es eingeschaltet?**. Daneben stehen die Tasten **verbinden** (während des Verbindens **abbrechen**, bei bestehender Verbindung **trennen**) und **vergessen**. Darunter folgt die Taste **geräte suchen** mit einem Hinweis. Rechts in der Titelbox steht der Firmwarestand des Pico, etwa **Bluetooth-Sender v2.5**.

1. Bringe den Kopfhörer oder Lautsprecher in Kopplungsbereitschaft, meist durch langes Halten der Ein-Taste, bis die LED blinkt.
2. Tippe auf **geräte suchen**. Während der Suche steht daneben, wie viele Geräte schon gefunden sind. Danach zeigt die Liste die vier Geräte mit dem stärksten Empfang.
3. Tippe Dein Gerät an. Der Pico koppelt es, verbindet sich und speichert es.

Danach verbindet und trennt die Taste in der Gerätezeile. Nach **trennen** oder **abbrechen** bleibt das Gerät getrennt, auch wenn es gerade noch dabei war, sich zu verbinden. Wieder verbunden wird es erst, wenn Du auf **verbinden** tippst oder das Radio aus- und wieder einschaltest. **vergessen** löscht nach einer Rückfrage die Kopplung im Pico, für eine neue Kopplung muss das Gerät wieder in Kopplungsbereitschaft. **geräte suchen** geht nur ohne bestehende Verbindung. Für ein anderes Gerät trennst Du zuerst, suchst dann und tippst das andere Gerät an.

Nach einem Neustart wartet der Pico kurz auf das gespeicherte Gerät und ruft es dann bis zu dreimal an. Das Gerät muss dafür nur eingeschaltet sein. Meldet es sich später von selbst, nimmt der Pico es an. Andere Geräte weist er ab. Gegenüber Kopfhörern und Lautsprechern heißt der Pico **RetroRadio** mit sechs Zeichen seiner Adresse dahinter, so lassen sich mehrere Sender unterscheiden.

### Was sich mit Bluetooth ändert

- Solange ein Bluetooth-Gerät verbunden ist, schweigen die eingebauten Lautsprecher. Ihre Lautstärke bleibt gespeichert.
- Jeder Lautstärkeregler des Radios regelt dann das Bluetooth-Gerät: Radio, SD-Player, Tagesansicht, Einstellungen und Weboberfläche. Drückst Du eine Lautstärketaste am Gerät, folgt der Regler. Das setzt voraus, dass das Gerät seine Lautstärke meldet.
- Nach dem Trennen ist das Radio stumm geschaltet, damit es nie unerwartet laut wird.
- Der Stereo-Line-Out führt während einer Verbindung den vollen Pegel, laut und leise macht das Bluetooth-Gerät. Ein Verstärker am Line-Out spielt dann entsprechend laut mit.
- Beim Start eines Senders oder Titels bleibt das Bluetooth-Gerät stumm, bis der erste Ton da ist. Beim Wechsel in ein anderes Modul schaltet das Radio den Ton ebenfalls stumm.

## Technische Beschreibung

Der Pico empfängt den Ton als I2S-Slave in allen Raten, die das Radio ausgibt, von 8.000 bis 96.000 Hz. Er rechnet ihn auf die 44,1 kHz um, die die A2DP-Quelle verlangt, und gleicht dabei die Drift zwischen den Takten von Radio und Pico aus. Am I2C-Bus ist er ein Slave mit der Adresse `0x42`. Das Radio fragt ihn alle 50 ms ab und tauscht mit ihm Befehle und Meldungen als Textzeilen in Blöcken mit Prüfsumme aus. Unter **Einstellungen -> Info & Neustart** steht `0x42` deshalb in der Zeile **I2C**.

Der Pico darf vor oder nach dem Radio starten. Ist das Radio aus oder der Bus blockiert, nimmt er sich vom Bus und meldet sich wieder an, sobald der Bus frei ist. Hält das Radio an, etwa beim Flashen, schaltet der Pico nach 0,3 s stumm, damit am Bluetooth-Gerät kein Rauschen ankommt.

Anschlüsse, Befehle, Verhalten und Log stehen in der [Beschreibung der Pico-Firmware](../bt-sender/README.md).

## Stand der Prüfung

Geprüft am Testgerät mit dem Pico am Programmieradapter: zehn Stunden Dauerbetrieb über Bluetooth ohne Aussetzer, Testtöne von 22.050 bis 96.000 Hz, der Wechsel zwischen zwei Bluetooth-Lautsprechern über die Einstellungsseite und das Flashen des Radios ohne Rauschen am Bluetooth-Gerät. Am 06.12.2026 wurde der Pico fest angelötet und an 5 V versorgt, ohne Programmieradapter. Das Radio spielt so über Bluetooth, auch im geschlossenen Gehäuse ohne Störungen der Funkverbindung.
