# UGREEN HDMI-Switch per WLAN steuern

Der ESP32-S3 steuert **PC auf Eingang 1** und **Fire TV auf Eingang 3**. Die an der Originalfernbedienung jeweils zweimal gemessenen NEC-Codes stehen fest in [src/infrared/codes.hpp](src/infrared/codes.hpp). Die Adresse ist `0x80`, der PC-Befehl `0x06` und der Fire-TV-Befehl `0x02`. Beide Eingänge funktionieren dadurch auch mit leerem Lernspeicher. Bereits im Flash gespeicherte Aufnahmen oder neu eingelernte Tasten haben Vorrang vor den festen Standardcodes.

Die Pulsfolge wird mit den NEC-Nennzeiten und einem 38-kHz-Träger gesendet. Die Datenbytes auf dem Draht lauten für PC `80 7F 06 F9` und für Fire TV `80 7F 02 FD`. Adresse und Befehl werden jeweils von ihrem bitweise invertierten Prüfbyte ergänzt.

## Anschließen

| ESP32-S3 | Verbindung |
| --- | --- |
| GPIO8 | OUT eines demodulierenden 38-kHz-IR-Empfängers mit aktivem Low-Ausgang und 3,3-V-Logik |
| GPIO6 | Steuereingang eines aktiv hohen, 3,3-V-kompatiblen IR-Sendemoduls mit Treiber |
| GND | Gemeinsame Masse mit Empfänger und Sender |

Verwendet werden eine einzelne 5-mm-IR-LED und ein dreibeiniger Empfänger mit dem Aufdruck „1838“. Für den Nahbereichstest ist die LED über 390 Ω an GPIO6 vorgesehen, ihre Kathode liegt an GND. Bei angenommener Flussspannung von 1,2 V fließen während eines Impulses ungefähr 5 mA. Für höhere LED-Ströme wird ein Transistortreiber mit passend dimensioniertem Vorwiderstand benötigt.

Für einen VS1838B gilt bei Blick auf die gewölbte Empfangsseite und nach unten zeigenden Beinen von links nach rechts OUT, GND und VCC. OUT kommt an GPIO8, GND an ESP-GND und VCC an 3V3. Diese Zuordnung setzt voraus, dass der konkrete Empfänger dem VS1838B entspricht. Die GPIO-Nummern beziehen sich auf die IO-Beschriftung des Boards.

Richte die Fernbedienung beim Einlernen auf den Empfänger am ESP32. Richte den Sender am ESP32 auf das IR-Fenster des Switches oder dessen externes IR-Empfangsauge. Pins und Sendefrequenz stehen in [src/infrared/config.hpp](src/infrared/config.hpp). Ein demodulierender Empfänger liefert die Hüllkurve. Die Firmware zeichnet deren Puls- und Pausenzeiten auf und verwendet beim Senden einen Träger von 38 kHz.

## WLAN und erster Start

1. Trage in `src/network/wifisecrets.hpp` bei `ssid` und `password` die Zugangsdaten deines 2,4-GHz-WLANs ein. Git ignoriert diese Datei. Nach einem frischen Checkout kannst du sie mit `Copy-Item src/network/wifisecrets.example.hpp src/network/wifisecrets.hpp` aus der [Vorlage](src/network/wifisecrets.example.hpp) anlegen. Wenn du die Datei erstmals nach einem Build anlegst oder später entfernst, führe vor dem nächsten Build `pio run -t clean` aus.
2. Schließe das Board per USB-Datenkabel an. Baue und übertrage die Firmware in PlatformIO über **Upload** oder mit `pio run -e heemol_s3 -t upload`. Falls der Bootloader manuell gestartet werden muss, halte BOOT gedrückt, tippe RESET an und lasse BOOT los.
3. Öffne den seriellen Monitor mit `pio device monitor -b 115200`. Drücke bei Bedarf RESET, um die Startmeldungen zu sehen. Die Meldung `HTTP-Status` enthält die aktuelle IP-Adresse und den Pfad `/api/status`.
4. Ohne konfigurierte SSID startet der ESP32 ein eigenes WLAN namens `HDMI-Switch-XXXX`. Das Passwort wird bei jedem Start neu erzeugt und im seriellen Monitor ausgegeben. Verbinde dich für die HTTP-Aufrufe mit diesem Netz. Die IP-Adresse ist in diesem Fall `192.168.4.1`.

Im zuletzt getesteten Heimnetz war der ESP unter `192.168.178.109` erreichbar. Der Router vergibt diese Adresse per DHCP. Die Desktop-Verknüpfungen verwenden diese Adresse ebenfalls.

Die Firmware begrenzt die WLAN-Sendeleistung im Clientmodus auf 8,5 dBm. Beim Vergleichstest scheiterte die Verbindung mit 20 dBm, während sie mit 8,5 dBm und 2 dBm gelang. Die Einstellung steht in `src/network/wifi.cpp`.

## Einlernen und schalten

Mit den festen Standardcodes kannst du sofort umschalten. Setze in PowerShell die Basisadresse auf die IP-Adresse aus dem seriellen Monitor. Für das zuletzt getestete Heimnetz lautet der Aufruf:

```powershell
$esp = "http://192.168.178.109"
curl.exe -X POST "$esp/api/pc/send"
curl.exe -X POST "$esp/api/fire-tv/send"
```

Beim eigenen WLAN des ESP32 verwende `$esp = "http://192.168.4.1"`.

| Aktion | PowerShell-Befehl |
| --- | --- |
| PC einlernen | `curl.exe -i -X POST "$esp/api/pc/learn"` |
| Fire TV einlernen | `curl.exe -i -X POST "$esp/api/fire-tv/learn"` |
| Status abfragen | `curl.exe "$esp/api/status"` |
| IR-Flanken scannen | `curl.exe -i -X POST "$esp/api/ir/scan"` |
| Auf PC umschalten | `curl.exe -i -X POST "$esp/api/pc/send"` |
| Auf Fire TV umschalten | `curl.exe -i -X POST "$esp/api/fire-tv/send"` |

Zum optionalen Ersetzen der Standardcodes starte **PC einlernen** und drücke innerhalb von zwölf Sekunden kurz **1** auf der UGREEN-Fernbedienung. Frage den Status ab. Sobald `busy` auf `false` steht und `message` den Text `Taste gespeichert.` enthält, kannst du **Fire TV einlernen** und **3** drücken. Beide Aufnahmen liegen dauerhaft im Flash (NVS). Ein erneuter Lernaufruf ersetzt die jeweilige Aufnahme, sobald ein gültiges Signal empfangen wurde.

Die POST-Aufrufe benötigen keinen Body. HTTP 202 bestätigt die Annahme des Auftrags. HTTP 409 meldet einen abgelehnten Auftrag, beispielsweise weil IR beschäftigt ist. `GET /api/status` liefert JSON mit der Verfügbarkeit von Sendecodes unter `pc` und `fireTv`, dem Beschäftigt-Flag `busy` und der letzten Meldung `message`. Die festen Standardcodes setzen `pc` und `fireTv` bereits nach dem Start auf `true`. Beim Umschalten bestätigt **IR-Befehl gesendet** die Ausgabe am ESP32. Den aktiven Eingang kannst du an der LED am UGREEN prüfen.

## Desktop-Verknüpfungen

Auf dem Windows-Desktop wurden zwei Verknüpfungen angelegt.

| Name | HTTP-Aufruf | Eingang |
| --- | --- | --- |
| TV_PC | `POST http://192.168.178.109/api/pc/send` | HDMI 1 |
| TV_FireTV | `POST http://192.168.178.109/api/fire-tv/send` | HDMI 3 |

Ein Doppelklick sendet den Befehl über PowerShell im Hintergrund. Bei einem Fehler erscheint eine Meldung. Die Verknüpfungen liegen lokal auf dem Desktop. Bei einer geänderten ESP-IP müssen ihre Zieladressen angepasst werden.

## Zwift auf dem 4K-Fernseher

Beim zuletzt geprüften Aufbau funktionierte Zwift mit folgenden Einstellungen bildschirmfüllend auf dem Fernseher.

| Einstellung | Geprüfter Wert |
| --- | --- |
| Windows-Hauptanzeige | Fernseher, als Anzeige 4 erkannt |
| Windows-Auflösung des Fernsehers | 3840 × 2160 |
| Bildwiederholfrequenz | 30 Hz |
| Windows-Skalierung des Fernsehers | 100 % |
| DPI-Kompatibilität von ZwiftApp.exe | Hohe DPI-Skalierung überschreiben, Skalierung durch Anwendung |
| Zwift-Spielauflösung | 2160p / 3840 × 2160 |
| Zwift-Anzeigemodus | Vollbild |

Die DPI-Option steht unter Eigenschaften von `C:\Program Files (x86)\Zwift\ZwiftApp.exe` → Kompatibilität → Hohe DPI-Einstellungen ändern. Nach einer Änderung muss Zwift vollständig beendet und neu gestartet werden.

Zwift öffnete das Vollbild weiterhin auf dem kleinen Hauptmonitor, solange der Fernseher als zusätzliche Anzeige eingerichtet war. Die Umstellung des Fernsehers zur Hauptanzeige korrigierte die Auswahl. Danach bestätigten Fenstergröße und Logdatei ein Vollbild mit 3840 × 2160 bei 100 % Skalierung. Die Hauptanzeige bleibt auf dem Fernseher eingestellt und kann in Windows unter System → Anzeige zurückgeändert werden.

Vor der Anpassung lief der Fernseher mit 4096 × 2160 bei 24 Hz. Die abgefragte Modusliste bot 3840 × 2160 mit maximal 30 Hz an. Die dokumentierten 30 Hz entsprechen dem geprüften Aufbau.

Die aktuelle Zwift-Konfiguration wurde unter `%LOCALAPPDATA%\Zwift\prefs.xml` gefunden, die Logdatei unter `%LOCALAPPDATA%\Zwift\Logs\Log.txt`. Die vorherige Windows-Monitoranordnung liegt lokal in `.pio/zwift-layout-before-primary.json`.

## Firmware

Der IR-Scan lauscht bis zu 30 Sekunden auf GPIO8 und endet beim ersten gültigen Pulszug. Im seriellen Monitor stehen Flankenanzahl, eventuelle Pufferüberläufe und die gemessenen Zeiten in Mikrosekunden. `+` kennzeichnet einen aktiven Low-Puls des Empfängers, `-` eine Pause. Der Scan speichert keine Taste. Die Lernaufrufe verwenden dieselbe Flankenaufnahme und speichern das Ergebnis für den jeweiligen Eingang.

Das PlatformIO-Ziel `heemol_s3` verwendet das ESP32-S3-Profil `lolin_s3_mini` mit 4 MB Flash. Die Firmware benötigt kein PSRAM. Sie verwendet C++23 und ESP-IDF. Ein FreeRTOS-Task führt IR-Aufträge nacheinander aus. Der Empfang erfasst GPIO-Flanken mit Zeitstempeln, die Ausgabe verwendet RMT mit 38-kHz-Träger. Die Module liegen unter `src/infrared`, `src/network` und `src/web`.

