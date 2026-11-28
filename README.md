# ESP32 Morse-Trainer

Ein Morse-Trainer mit Touchdisplay, echter Morsetaste und aktivem Summer. Das Menü bietet freies Morsen, Buchstaben- und Hörtraining sowie eine **Namens-Challenge** für Veranstaltungen mit druckbaren Urkunden.

**[Morse-Trainer öffnen und per USB installieren](https://basti0772.github.io/morsetrainer/)**

## Installation per USB

1. Einen klassischen **ESP32 mit 4 MB Flash** (z. B. ein ESP32-WROOM-32-DevKit) über ein USB-Datenkabel anschließen. Einen eventuell geöffneten seriellen Monitor schließen.
2. Die Projektseite oben in Chrome oder Edge am Computer öffnen. **Per USB flashen** anklicken und den USB-Port des ESP32 auswählen.
3. Im Installationsdialog **ESP32 Morse-Trainer mit Namens-Challenge** auswählen. Bei einem Update des Trainers **Erase device** abgewählt lassen, um die vorhandene Kalibrierung, Statistik und LittleFS-Teilnehmerdaten zu behalten. Eine vollständige Löschung entfernt diese Daten.
4. Nach dem Neustart bei der ersten Inbetriebnahme die vier Fadenkreuze antippen. Später ist das unter **Einstellungen → Touch kalibrieren** erneut möglich.

Die fertige Firmware wurde auf einem ESP32-D0WD-V3 Rev. 3.1 über USB geflasht. Der Installer lädt Bootloader, Partitionstabelle, OTA-Startdaten und Anwendung direkt aus [diesem Repository](firmware/manifest.json). Die enthaltenen Binärdateien sind für die klassische ESP32-Chipfamilie gebaut. Wenn das automatische Verbinden fehlschlägt, beim Verbindungsaufbau **BOOT** gedrückt halten und nach erfolgreicher Verbindung loslassen.

## Teile für den Nachbau

- ESP32-DevKit mit USB-Datenanschluss, herausgeführten GPIOs und 4 MB Flash
- SPI-TFT mit **ILI9341**, 320 × 240 Pixel, resistivem **XPT2046**-Touchcontroller und 3,3-V-Logik
- Ein Schließertaster oder eine einfache Morsetaste
- Ein **aktiver KY-012** mit Signaleingang und GND
- USB-Datenkabel und Verbindungsleitungen

## Pinbelegung

Die Zahlen sind die **GPIO-Nummern** des ESP32. Display und Touch teilen sich drei SPI-Leitungen und haben jeweils einen eigenen Chip-Select. Bei getrennten Pins am Modul beide in derselben Tabellenzeile genannten Anschlüsse verdrahten.

| ESP32 | Anschluss am Modul | Funktion |
|---|---|---|
| GPIO18 | TFT `SCK` und Touch `T_CLK` | SPI-Takt |
| GPIO23 | TFT `SDI/MOSI` und Touch `T_DIN` | Daten vom ESP32 |
| GPIO19 | TFT `SDO/MISO` und Touch `T_DO` | Daten zum ESP32 |
| GPIO15 | TFT `CS` | Display auswählen |
| GPIO2 | TFT `DC` bzw. `D/C` | Daten oder Befehl |
| GPIO4 | TFT `RESET` bzw. `RST` | Display-Reset |
| GPIO32 | Touch `T_CS` | Touchcontroller auswählen |
| GPIO21 | Ein Kontakt der Morsetaste | Anderer Kontakt an GND. Interner Pull-up, gedrückt = LOW |
| GPIO22 | KY-012 `S` (Signal) | KY-012 `–` an GND. HIGH = Ton |
| GND | TFT `GND`, Taster-Rückleitung und KY-012 `–` | Gemeinsame Masse |
| 3V3 | TFT `VCC` bei einem 3,3-V-kompatiblen Breakout | Versorgung des Displaymoduls |

**Hintergrundbeleuchtung:** Beim MSP2807-Breakout mit `LED`-Steuereingang kommt `LED` für Dauerlicht an 3V3. Bei anderen Modulen gelten deren Angaben zur Versorgung und Strombegrenzung der Hintergrundbeleuchtung. Die Firmware fragt den Touchcontroller per SPI ab. `T_IRQ` und die SD-Kartenanschlüsse bleiben frei. [Pinliste des MSP2807](https://www.lcdwiki.com/2.8inch_SPI_Module_ILI9341_SKU%3AMSP2807)

**Summer:** Beim hier verwendeten KY-012 liegen Signal und Masse zwischen GPIO22 und GND. Bei Modulen mit abweichender Beschriftung die Anschlussbelegung des Herstellers prüfen. [Anschlussbelegung des aktiven KY-012](https://sensorkit.joy-it.net/de/sensors/ky-012)

## Erster Funktionstest

Unter **Freies Morsen** die Taste einmal kurz drücken und loslassen. Der Summer soll während des Drucks ertönen. Nach der Zeichenpause erscheint **E**. Über **Einstellungen** lässt sich die Geschwindigkeit in Wörtern pro Minute (WPM) ändern.

Für die **Namens-Challenge** den gleichnamigen Menüpunkt öffnen, mit dem WLAN **Morse-Challenge** verbinden und das angezeigte Passwort eingeben. Die Veranstaltungsleitung startet das Training im [lokalen Browsermenü des ESP32](http://192.168.4.1). Dort lassen sich auch Teilnehmer löschen, als CSV exportieren und persönliche A4-Urkunden drucken.

## Selbst kompilieren

Der veröffentlichte Stand verwendet **Arduino-ESP32 3.3.12**, **TFT_eSPI 2.5.43** und das Boardprofil **ESP32 Dev Module** (`esp32:esp32:esp32`) mit der Standard-Partitionierung für 4 MB. WLAN, Webserver, Preferences und LittleFS sind im ESP32-Core enthalten.

1. In der Arduino IDE den ESP32-Core von Espressif und TFT_eSPI von Bodmer in den genannten Versionen installieren.
2. [User_Setup_MorseTrainer.h](hardware/User_Setup_MorseTrainer.h) in den Ordner `User_Setups` der installierten TFT_eSPI-Bibliothek kopieren. In deren `User_Setup_Select.h` die aktive Zeile `#include <User_Setup.h>` durch `#include <User_Setups/User_Setup_MorseTrainer.h>` ersetzen. Damit verwendet auch der Bibliothekscode die oben dokumentierten Pins.
3. [MorseTrainer.ino](MorseTrainer/MorseTrainer.ino) öffnen, **ESP32 Dev Module** und den USB-Port wählen und kompilieren oder hochladen.

Mit entsprechend eingerichtetem Arduino CLI funktioniert derselbe Build aus dem Repository-Stamm:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 MorseTrainer
arduino-cli upload --fqbn esp32:esp32:esp32 --port COM4 MorseTrainer
```

`COM4` durch den eigenen Port ersetzen. Der separate [KY-012-Testsketch](KY012Test/KY012Test.ino) schaltet ausschließlich den Summer im 500-ms-Takt.

## Webseite veröffentlichen

GitHub Pages liefert die Projektseite und die vier Firmwareteile gemeinsam aus dem Branch `gh-pages` aus. Zum Ausrollen eines geprüften Stands von `main` den Branch per Fast-Forward aktualisieren (`git push origin main:gh-pages`).
