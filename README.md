# WLAN-Fernbedienung für den UGREEN HDMI-Switch

Mit diesem Projekt lässt sich am Fernseher per WLAN zwischen PC und Fire TV umschalten. Ein HTTP-Aufruf genügt: Der ESP32-S3 sendet über eine Infrarot-LED denselben Tastencode wie die mitgelieferte Fernbedienung. So lässt sich die Quellenwahl zum Beispiel in ein Skript oder eine Desktop-Verknüpfung einbauen.

Zum Einsatz kommt der **UGREEN HDMI Switch 3 in 1 Out 4K@60Hz HDMI Splitter mit Fernbedienung**. Er verbindet drei HDMI-Quellen mit einem Bildschirm. Die Firmware steuert im hier gezeigten Aufbau zwei davon: **Taste 1** wählt den PC an HDMI 1, **Taste 3** den Fire TV an HDMI 3. Beide Tastencodes sind bereits hinterlegt.

| UGREEN-Switch | ESP32-S3 auf Lochrasterplatine | Montierter IR-Sender |
| :---: | :---: | :---: |
| <img src="doc/pic/Switch.jpeg" alt="Verkabelter UGREEN HDMI-Switch hinter dem Bildschirm" width="230"> | <img src="doc/pic/Device.jpeg" alt="Bestückte Platine mit ESP32-S3 und IR-LED neben dem USB-Netzteil" width="230"> | <img src="doc/pic/Installed_trans.jpeg" alt="Hinter dem Bildschirm befestigte Platine mit seitlich ausgerichteter IR-LED" width="230"> |

## Hardware und Verdrahtung

Für den Nachbau brauchst du ein ESP32-S3-Board, ein USB-Datenkabel zum Flashen und einen IR-Sender. Im abgebildeten Aufbau sitzt eine 5-mm-IR-LED auf einer Lochrasterplatine. Der zusätzliche 38-kHz-IR-Empfänger mit der Aufschrift „1838“ dient zum Einlernen und Prüfen von Fernbedienungssignalen. Zum Umschalten mit den hinterlegten Codes genügt der Sender.

| Anschluss am ESP32-S3 | Verbindung |
| --- | --- |
| GPIO6 | Für kurze Distanzen über 390 Ω an die Anode der IR-LED, Kathode an GND. Alternativ an den aktiv hohen Steuereingang eines 3,3-V-kompatiblen IR-Sendemoduls mit Treiber. |
| GPIO8 | OUT des demodulierenden IR-Empfängers mit aktivem Low-Ausgang und 3,3-V-Logik |
| 3V3 | VCC des 3,3-V-kompatiblen Empfängers |
| GND | Gemeinsame Masse für ESP32-S3, Sender und Empfänger |

Prüfe die Pinbelegung deines Empfängers anhand seiner Typbezeichnung. Richte die IR-LED auf das Empfangsfenster des Switches oder auf dessen externes IR-Empfangsauge. Die GPIOs und die Trägerfrequenz von 38 kHz sind in der [IR-Konfiguration](src/infrared/config.hpp) festgelegt.

## Firmware installieren

1. Öffne das Projekt in PlatformIO. Die Umgebung `heemol_s3` verwendet ESP-IDF und das Boardprofil `lolin_s3_mini`.
2. Wähle den WLAN-Modus vor dem Build:
   - **Heimnetz:** Kopiere `src/network/wifisecrets.example.hpp` nach `src/network/wifisecrets.hpp` und trage dort `ssid` und `password` für dein 2,4-GHz-WLAN ein. Git ignoriert die Datei mit den Zugangsdaten. Wenn du sie nach einem früheren Build erstmals anlegst oder entfernst, führe `pio run -t clean` aus.
   - **Eigenes WLAN des ESP32:** Lass die SSID leer. Der ESP32 öffnet dann das Netz `HDMI-Switch-XXXX`. Das bei jedem Start neu erzeugte Passwort erscheint im seriellen Monitor.
3. Schließe das Board per USB an und übertrage die Firmware mit `pio run -e heemol_s3 -t upload`.
4. Öffne den seriellen Monitor mit `pio device monitor -b 115200`. Drücke bei Bedarf RESET, um die Startmeldungen erneut zu sehen. Die Zeile mit `HTTP-Status` enthält die vollständige Status-URL.

## Eingang umschalten

Verbinde deinen Rechner mit demselben WLAN wie den ESP32. Im eigenen WLAN des ESP32 kannst du die folgenden Befehle direkt verwenden. Im Heimnetz ersetzt du `192.168.4.1` durch die Adresse aus dem seriellen Monitor. Verwende unter Windows PowerShell für die Beispiele `curl.exe`.

```sh
# PC an HDMI 1 auswählen
curl -X POST http://192.168.4.1/api/pc/send

# Fire TV an HDMI 3 auswählen
curl -X POST http://192.168.4.1/api/fire-tv/send

# Ergebnis des letzten Auftrags abrufen (auch im Browser möglich)
curl http://192.168.4.1/api/status
```

Die POST-Aufrufe benötigen keinen Body. HTTP `202 Accepted` bedeutet, dass der ESP32 den Auftrag angenommen hat. Bei `409 Conflict` und der Antwort `IR beschäftigt.` warte, bis `busy` wieder `false` ist. Im JSON-Status zeigen `pc` und `fireTv` an, ob ein Sendecode für die jeweilige Quelle verfügbar ist. Die Meldung `IR-Befehl gesendet.` bestätigt die Ausgabe an der IR-LED. Welchen Eingang der Switch tatsächlich gewählt hat, erkennst du an seiner Eingangs-LED.

## Fernbedienung einlernen und IR-Empfang prüfen

Die [hinterlegten NEC-Codes](src/infrared/codes.hpp) stammen von der UGREEN-Fernbedienung. Wenn du einen Code ersetzen möchtest, starte den passenden Lernauftrag und richte die Fernbedienung auf den **Empfänger am ESP32**.

| HTTP-Aufruf | Aktion |
| --- | --- |
| `POST /api/pc/learn` | Innerhalb von 12 Sekunden Taste **1** kurz drücken, um den PC-Code zu speichern. |
| `POST /api/fire-tv/learn` | Innerhalb von 12 Sekunden Taste **3** kurz drücken, um den Fire-TV-Code zu speichern. |
| `POST /api/ir/scan` | Bis zu 30 Sekunden auf einen gültigen IR-Pulszug warten und die Pulszeiten in Mikrosekunden im seriellen Monitor ausgeben. Die gespeicherten Codes bleiben erhalten. |

Rufe nach dem Einlernen `GET /api/status` auf. Die Meldung `Taste gespeichert.` bestätigt, dass die Aufnahme im Flash liegt. Sie hat für diese Quelle auch nach einem Neustart Vorrang vor dem Standardcode.

## KI-Hinweis zur Dokumentation

Diese README wurde mit Unterstützung künstlicher Intelligenz auf Grundlage des Quellcodes, der vorhandenen Projektnotizen und der Fotos überarbeitet. Die technischen Angaben beschreiben den hier dokumentierten Aufbau.
