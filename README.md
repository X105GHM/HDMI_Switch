# UGREEN HDMI-Switch per WLAN steuern

Der ESP32-S3 steuert **PC auf Eingang 1** und **Fire TV auf Eingang 3**. Die an der Originalfernbedienung jeweils zweimal gemessenen NEC-Codes stehen fest in [src/infrared/codes.hpp](src/infrared/codes.hpp). Die Adresse ist `0x80`, der PC-Befehl `0x06` und der Fire-TV-Befehl `0x02`. Beide Eingänge funktionieren dadurch auch mit leerem Lernspeicher. Bereits im Flash gespeicherte Aufnahmen oder neu eingelernte Tasten haben Vorrang vor den festen Standardcodes.

Die Pulsfolge wird mit den NEC-Nennzeiten und einem 38-kHz-Träger gesendet. Die Datenbytes auf dem Draht lauten für PC `80 7F 06 F9` und für Fire TV `80 7F 02 FD`. Adresse und Befehl werden jeweils von ihrem bitweise invertierten Prüfbyte ergänzt.

## Anschließen

| ESP32-S3 | Verbindung |
| --- | --- |
| GPIO8 | OUT eines demodulierenden 38-kHz-IR-Empfängers mit aktivem Low-Ausgang und 3,3-V-Logik |
| GPIO6 | Steuereingang eines aktiv hohen, 3,3-V-kompatiblen IR-Sendemoduls mit Treiber |
| GND | Gemeinsame Masse mit Empfänger und Sender |

Die Spannungsversorgung richtet sich nach dem Datenblatt deiner Module. Eine einzelne IR-LED braucht einen passenden Vorwiderstand und einen Transistortreiber. Der GPIO steuert den Treiber. Am ESP32-Eingang sind maximal 3,3-V-Logikpegel vorgesehen. Die GPIO-Nummern beziehen sich auf die IO-Beschriftung. Die Pinreihenfolge am Stecker hängt vom Modul ab.

Richte die Fernbedienung beim Einlernen auf den Empfänger am ESP32. Richte den Sender am ESP32 auf das IR-Fenster des Switches oder dessen externes IR-Empfangsauge. Pins und Sendefrequenz stehen in [src/infrared/config.hpp](src/infrared/config.hpp). Ein demodulierender Empfänger liefert die Hüllkurve. Die Firmware zeichnet deren Puls- und Pausenzeiten auf und verwendet beim Senden einen Träger von 38 kHz.

## WLAN und erster Start

1. Trage in `src/network/wifisecrets.hpp` bei `ssid` und `password` die Zugangsdaten deines 2,4-GHz-WLANs ein. Git ignoriert diese Datei. Nach einem frischen Checkout kannst du sie mit `Copy-Item src/network/wifisecrets.example.hpp src/network/wifisecrets.hpp` aus der [Vorlage](src/network/wifisecrets.example.hpp) anlegen. Wenn du die Datei erstmals nach einem Build anlegst oder später entfernst, führe vor dem nächsten Build `pio run -t clean` aus.
2. Schließe das Board per USB-Datenkabel an. Baue und übertrage die Firmware in PlatformIO über **Upload** oder mit `pio run -e heemol_s3 -t upload`. Falls der Bootloader manuell gestartet werden muss, halte BOOT gedrückt, tippe RESET an und lasse BOOT los.
3. Öffne den seriellen Monitor mit `pio device monitor -b 115200`. Drücke bei Bedarf RESET, um die Startmeldungen zu sehen. Die Meldung `HTTP-Status` enthält die aktuelle IP-Adresse und den Pfad `/api/status`.
4. Ohne konfigurierte SSID startet der ESP32 ein eigenes WLAN namens `HDMI-Switch-XXXX`. Das Passwort wird bei jedem Start neu erzeugt und im seriellen Monitor ausgegeben. Verbinde dich für die HTTP-Aufrufe mit diesem Netz. Die IP-Adresse ist in diesem Fall `192.168.4.1`.

## Einlernen und schalten

Setze in PowerShell die Basisadresse einmal auf die IP-Adresse aus dem seriellen Monitor. Für das eigene WLAN des ESP32 lautet sie `$esp = "http://192.168.4.1"`.

| Aktion | PowerShell-Befehl |
| --- | --- |
| PC einlernen | `curl.exe -i -X POST "$esp/api/pc/learn"` |
| Fire TV einlernen | `curl.exe -i -X POST "$esp/api/fire-tv/learn"` |
| Status abfragen | `curl.exe "$esp/api/status"` |
| IR-Flanken scannen | `curl.exe -i -X POST "$esp/api/ir/scan"` |
| Auf PC umschalten | `curl.exe -i -X POST "$esp/api/pc/send"` |
| Auf Fire TV umschalten | `curl.exe -i -X POST "$esp/api/fire-tv/send"` |

Starte zuerst **PC einlernen** und drücke innerhalb von zwölf Sekunden kurz **1** auf der UGREEN-Fernbedienung. Frage den Status ab. Sobald `busy` auf `false` steht und `message` den Text `Taste gespeichert.` enthält, kannst du **Fire TV einlernen** und **3** drücken. Beide Aufnahmen liegen dauerhaft im Flash (NVS). Ein erneuter Lernaufruf ersetzt die jeweilige Aufnahme, sobald ein gültiges Signal empfangen wurde.

Die POST-Aufrufe benötigen keinen Body. HTTP 202 bestätigt die Annahme des Auftrags. HTTP 409 bedeutet, dass IR beschäftigt ist oder die Taste zuerst eingelernt werden muss. `GET /api/status` liefert JSON mit den Lernzuständen `pc` und `fireTv`, dem Beschäftigt-Flag `busy` und der letzten Meldung `message`. Beim Umschalten bestätigt **IR-Befehl gesendet** die Ausgabe am ESP32. Den aktiven Eingang kannst du an der LED am UGREEN prüfen.

## Firmware

Der IR-Scan lauscht bis zu 30 Sekunden auf GPIO8 und endet beim ersten gültigen Pulszug. Im seriellen Monitor stehen Flankenanzahl, eventuelle Pufferüberläufe und die gemessenen Zeiten in Mikrosekunden. `+` kennzeichnet einen aktiven Low-Puls des Empfängers, `-` eine Pause. Der Scan speichert keine Taste. Die Lernaufrufe verwenden dieselbe Flankenaufnahme und speichern das Ergebnis für den jeweiligen Eingang.

Das PlatformIO-Ziel `heemol_s3` verwendet das ESP32-S3-Profil `lolin_s3_mini` mit 4 MB Flash. Die Firmware benötigt kein PSRAM. Sie verwendet C++23, ESP-IDF und einen FreeRTOS-Task für den seriellen Zugriff auf die RMT-Sende- und Empfangskanäle. Die Module liegen unter `src/infrared`, `src/network` und `src/web`.

