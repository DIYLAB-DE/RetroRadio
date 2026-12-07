# Bauteile für Rev.2

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > Bauteile für Rev.2

Die Stückzahlen beziehen sich auf den Aufbau mit zwei Visaton BF 37 und analogem Stereo-Line-Out, der Bluetooth-Sender ist optional. Die [Aufbauanleitung](Aufbau.md) zeigt die Verbindung der Baugruppen, die [Fotogalerie](Fotogalerie.md) hilft bei der Zuordnung.

## Displayboard

Benötigt wird das [Waveshare ESP32-S3-Touch-LCD-7](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7) mit **800 x 480 Pixeln**. Die **SKU 27078 ist bei beiden PCB-Revisionen identisch** und unterscheidet die Speicherbestückung nicht.

> Das ähnlich aussehende [ESP32-S3-Touch-LCD-7B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7B) mit **1024 x 600 Pixeln** ist für RetroRadio **nicht geeignet**. Kaufe die Modellvariante ohne das abschließende **B**.

Die PCB-Revision erkennst Du am Versionsaufdruck direkt auf der Displayplatine:

| PCB-Revision | Flash | PSRAM | SKU |
| --- | --- | --- | --- |
| v1.1 | 8 MB | 8 MB | 27078 |
| v1.2 | 16 MB | 8 MB | 27078 |

## Audio-Ausbauvarianten

| Lautsprecher | Line-Out | Bluetooth | Benötigte Teile | Verdrahtung |
| :---: | :---: | :---: | --- | --- |
| ✓ | | | Zwei Adafruit MAX98357A, zwei Lautsprecher | [Blatt 3](hardware/pläne/RetroRadio-Verdrahtungsplan-3.png) |
| | ✓ | | Ein Adafruit PCM5102, eine Klinkenbuchse | [Blatt 4](hardware/pläne/RetroRadio-Verdrahtungsplan-4.png) |
| | | ✓ | Ein M5Stamp Pico DIY Kit | [Blatt 5](hardware/pläne/RetroRadio-Verdrahtungsplan-5.png) |
| ✓ | ✓ | | Zwei Adafruit MAX98357A, zwei Lautsprecher, ein Adafruit PCM5102, eine Klinkenbuchse | [Blatt 6](hardware/pläne/RetroRadio-Verdrahtungsplan-6.png) |
| ✓ | | ✓ | Zwei Adafruit MAX98357A, zwei Lautsprecher, ein M5Stamp Pico DIY Kit | [Blatt 7](hardware/pläne/RetroRadio-Verdrahtungsplan-7.png) |
| | ✓ | ✓ | Ein Adafruit PCM5102, eine Klinkenbuchse, ein M5Stamp Pico DIY Kit | [Blatt 8](hardware/pläne/RetroRadio-Verdrahtungsplan-8.png) |
| ✓ | ✓ | ✓ | Zwei Adafruit MAX98357A, zwei Lautsprecher, ein Adafruit PCM5102, eine Klinkenbuchse, ein M5Stamp Pico DIY Kit | [Blatt 1](hardware/pläne/RetroRadio-Verdrahtungsplan-1.png) |

Zu den Lautsprecherzweigen gehören außerdem die Widerstände für die Kanalwahl, die Versorgungselkos und die Lautsprecherabschaltung mit den beiden FETs und dem 47-kΩ-Widerstand. Zum Line-Out mit dem Adafruit-DAC gehören die beiden 1-kΩ-Widerstände. Zum Bluetooth-Sender gehören eine Buchsenleiste 1 x 4, Kabel mit Dupont-Buchsen und ein Grove-Kabel ohne die Ader für VCC, die Anleitung zum [Bluetooth-Sender](Bluetooth-Sender.md) beschreibt sie. Die Bauteile der nicht benötigten Audio-Zweige entfallen. Die [Aufbauanleitung](Aufbau.md#audio-ausbauvarianten) beschreibt die Auswahl und Verdrahtung.

Die [alternative PCM5102A-Modulbauform](Aufbau.md#alternatives-pcm5102a-modul) mit eigener Klinkenbuchse ist separat beschrieben und noch nicht am RetroRadio erprobt. Bei Nutzung ihrer Modulbuchse entfallen die externe Klinkenbuchse und die beiden zusätzlichen 1-kΩ-Widerstände der folgenden Adafruit-Stückliste. Die mechanische Befestigung ist anzupassen.

## Bauteile

| Anzahl | Bauteil | Verwendung |
| --- | --- | --- |
| 1 | Waveshare ESP32-S3-Touch-LCD-7, SKU 27078, 800 x 480, 8 MB PSRAM, 8 oder 16 MB Flash | Display und Hauptcontroller |
| 2 | Adafruit MAX98357A | Linker und rechter Mono-Verstärker |
| 1 | Adafruit PCM5102 | Stereo-Line-Out |
| 2 | Visaton BF 37, 4 Ohm | Lautsprecher der Rev.2 |
| 2 | N-Kanal-FET, fotografierte Varianten 2N7000 oder AO3400 | Lautsprecherabschaltung, Anschlussfolge am konkreten Typ prüfen |
| 1 | 100 kΩ | Linke Kanalwahl |
| 1 | 680 kΩ | Rechte Kanalwahl |
| 1 | 47 kΩ | Gemeinsamer Gate-Pulldown |
| 2 | 1 kΩ | Je eine Line-Out-Signalleitung |
| 2 | Elko 100 µF / 25 V | Je ein Verstärker |
| 1 | Tiny-RTC HW-111 mit DS1307 | Uhr, Umbau und Betriebsgrenzen in der Aufbauanleitung |
| 1 | CR2032 | RTC-Batterie |
| 1 | [3,5-mm-Klinkenbuchse](https://www.amazon.de/dp/B0GXCL5WSP) | Stereo-Line-Out an der Gehäuserückseite, im fotografierten Aufbau vierpolig mit einem freien Kontakt. Wärmeempfindlich, [Löthinweis beachten](Aufbau.md#stereo-line-out). |
| nach Bedarf | Anschlussleitungen und passende Steckverbinder für das Waveshare-Board | I2S, I2C, Versorgung und Abschaltung |
| 1 | [UGREEN USB-C-Winkeladapter, 90 Grad](https://www.amazon.de/dp/B0FNCT8NS7) | Im gezeigten Gehäuseaufbau zur Anschlussführung verwendet |
| 1 | USB-Datenkabel | Programmierung und Einrichtung |
| optional | MicroSD-Karte | Musik für den SD-Player |
| optional | [M5Stamp Pico DIY Kit](https://docs.m5stack.com/en/core/stamp_pico_diy_kit), K051-B, mit Programmieradapter | [Bluetooth-Sender](Bluetooth-Sender.md) für Kopfhörer und Lautsprecher |
| 1 | Geeignete USB-C-Stromversorgung | Empfehlung: offizielles Raspberry-Pi-Netzteil, 5,1 V / 3,0 A |

Empfohlen wird das offizielle Raspberry-Pi-USB-C-Netzteil mit 5,1 V / 3,0 A in [Schwarz](https://www.berrybase.de/offizielles-raspberry-pi-usb-c-netzteil-5-1v-3-0a-eu-schwarz) oder Weiß. Bei moderater Lautstärke lassen sich die Geräte auch an Rechner-USB-Buchsen betreiben.

## Gehäuse und Montage

- Funkelndes TINMORRY PETG Filament von Amazon für den aktuellen Aufbau.
- Gedrucktes Gehäuse, Lautsprecherabdeckung, zwei BF-37-Einsätze, Grundplatte und Aufsteller aus den [3MF- und STEP-Dateien](hardware/README.md).
- Vier Bolzen mit M2,5-Gewinde und 4 mm langem Körper sowie zwei Bolzen mit M3-Gewinde und 15 mm langem Körper. **Nur die Außengewinde werden passend gekürzt.**
- Selbstschneidende Schrauben mit Sortimentsbezeichnung M2*5 für DAC, Verstärker und RTC. Keine metrischen M2-Maschinenschrauben daraus ableiten.
- Weitere Schrauben M2,5 und M3 in passender Länge, Schraubensortimente und Auswahlhinweise stehen in der Hardwareübersicht.
- UV-Resin und UV-Lampe für die fotografierte Verklebung der Lautsprechereinsätze.

Für die frühere Rev.1 werden statt BF 37 zwei Visaton SC 4.9 FL mit 8 Ohm und die zugehörigen Einsätze verwendet. Die Flashgröße ist unabhängig von dieser Gehäuse- und Lautsprechervariante.

## Werkzeug

Benötigt werden Lötausrüstung, Seitenschneider, passende Schraubendreher beziehungsweise Innensechskantschlüssel und ein Multimeter mit Durchgangsprüfung. Zum Kürzen der Außengewinde ein geeignetes Trenn- und Entgratwerkzeug verwenden. Gedruckte Teile vor der Montage auf Passung prüfen.

[RetroRadio](../README.md) > [Dokumentation](../README.md#dokumentation) > Bauteile für Rev.2
