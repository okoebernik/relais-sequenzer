# ESP32 Relais Sequencer

Arduino-IDE-Sketch fuer einen ESP32, der bis zu 8 Relais nacheinander einschaltet, fuer eine einstellbare Zeit haelt, ausschaltet und nach einer einstellbaren Pause zum naechsten Relais wechselt.

## Nutzung

1. Ordner `ESP32_Relais_Sequencer` in der Arduino IDE oeffnen.
2. Board `ESP32 Dev Module` oder dein konkretes ESP32-Board auswaehlen.
3. Sketch flashen.
4. Mit dem WLAN `ESP32-Relais-Setup` verbinden.
5. Passwort `relais1234` verwenden.
6. Browser oeffnen: `http://192.168.4.1`

## Arduino-IDE-Einstellungen

Bei den getesteten Boards war diese Kombination stabil:

- Flash Mode: `DIO`
- Flash Frequency: `40MHz`
- PSRAM: `Disabled`

Wenn im seriellen Monitor beim Start `clock div:1` steht, laeuft der Flash mit 80 MHz. Bei Bootproblemen `Flash Frequency` auf `40MHz` stellen. Danach sollte im Bootlog `clock div:2` stehen.

## Einstellbar im Webinterface

- Anzahl der aktiven Relais: 1 bis 8
- GPIO pro Relais
- Haltezeit pro Relais in Millisekunden
- Pausenzeit pro Relais in Millisekunden
- Relais-Logik: `LOW = angezogen` oder `HIGH = angezogen`
- Automatischer Start nach Neustart mit 5 Sekunden Startverzoegerung

## Standard-GPIOs

Relais 1 bis 8 verwenden ab Werk:

`32, 33, 25, 26, 27, 14, 12, 13`

Der Sketch blockiert bekannte Problem-Pins automatisch:

- GPIO 34 bis 39: nur Eingaenge
- GPIO 6 bis 11: Flash-Speicher
- GPIO 0, 2, 4, 5, 15: Boot-Strapping-Pins
- GPIO 16 und 17: auf manchen ESP32-WROVER/PSRAM-Boards belegt
- GPIO 1 und 3: serielle Schnittstelle

GPIO 12 ist fuer Relais 7 freigegeben, obwohl er ebenfalls ein Boot-Strapping-Pin ist. Wenn der ESP32 damit nicht startet, Relais 7 beim Booten abziehen oder auf einen anderen GPIO legen.

## Hinweis zu Relaismodulen

Die Relais-Logik ist standardmaessig `HIGH = angezogen`. Wenn dein Relaismodul aktiv LOW arbeitet, im Webinterface auf `LOW = angezogen` umstellen.

## Wenn der ESP32 im Bootloop haengt

Sehr haeufig ist das kein Software-Crash, sondern ein Brownout: Das Relaisboard zieht beim Start zu viel Strom oder haengt am 3,3-V-Pin. Relaismodule am besten mit separater 5-V-Versorgung betreiben und GND der Versorgung mit GND des ESP32 verbinden.

Zum Eingrenzen einmal testweise ohne angeschlossenes Relaisboard booten. Wenn der ESP32 dann stabil startet, liegt es sehr wahrscheinlich an Versorgung, Relaislogik oder Verdrahtung.

Diese Version schaltet aktiv-LOW-Relais schonender:

- Aus: GPIO als `INPUT_PULLUP`
- Ein: GPIO als `OUTPUT LOW`

Autostart beginnt erst 5 Sekunden nach dem Booten. So bleiben WLAN, Webserver und Relais-Pins beim Start stabil.
