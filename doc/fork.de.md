# Änderungen in diesem Fork

[English](../README.md#changes-in-this-fork)

Inoffizieller Fork von [snapcast/snapcast](https://github.com/snapcast/snapcast) mit zusätzlichen Fehlerbehebungen, Stand `develop` vom 2. Dezember 2026.
Sie laufen auf einem Server mit Debian 13 und Music Assistant, die meisten anderen Kombinationen sind nur durch die automatischen Tests abgedeckt.

![Snapcast](img/hero.jpg)

| Problem | Lösung | Issue |
|---|---|---|
| Nach einem Stromausfall kann `server.json` leer sein, alle Clients starten mit 100 % Lautstärke | Die Datei wird erst vollständig geschrieben und dann ausgetauscht. Geht das nicht (z. B. einzeln in einen Container eingebundene Datei), wird sie wie bisher überschrieben | [#1569](https://github.com/snapcast/snapcast/issues/1569) |
| Ein langsamer Datenträger hält beim Speichern Audio und Zeitabgleich aller Clients an | Gespeichert wird in einem eigenen Thread, Statusabfragen lösen kein Speichern mehr aus | [#1570](https://github.com/snapcast/snapcast/issues/1570) |
| `tcp://[::1]:1704` wird nicht verstanden | IPv6-Adressen in eckigen Klammern werden unterstützt | [#1472](https://github.com/snapcast/snapcast/issues/1472) |
| Ein TCP-Stream kann nicht auf `[::]` lauschen | Gleiche Korrektur, z. B. `tcp://[::]:4953?name=test&mode=server` | [#1198](https://github.com/snapcast/snapcast/issues/1198) |
| Der Windows-Client stürzt bei Verbindung über IPv6 ab | Die MAC-Adresse wird auch bei IPv6 gefunden | [#1581](https://github.com/snapcast/snapcast/issues/1581) |
| Der Windows-Client beendet sich, wenn das Audiogerät verschwindet, z. B. im Standby oder beim Abschalten des Bildschirms | Das Audiogerät wird neu geöffnet | [#856](https://github.com/snapcast/snapcast/issues/856) |
| Ein Client, der sich nach einem Absturz neu verbindet, ignoriert Lautstärke und Stream-Wechsel | Änderungen gehen an alle Verbindungen des Clients, tote werden nach etwa 20 s getrennt | [#1575](https://github.com/snapcast/snapcast/issues/1575), [PR 1576](https://github.com/snapcast/snapcast/pull/1576) von @CarlosDerSeher |
| Der Client hängt mit PipeWire beim Beenden oder Stream-Wechsel | Die PipeWire-Schleife wird ausdrücklich beendet | [#1516](https://github.com/snapcast/snapcast/issues/1516) |
| 24-Bit-Streams werden mit PipeWire falsch abgespielt | Das richtige Format wird gemeldet | [PR 1550](https://github.com/snapcast/snapcast/pull/1550) von @dschrempf |
| AirPlay rauscht nur mit Shairport Sync 5 | `sampleformat` lässt sich für AirPlay-Quellen einstellen | [#1545](https://github.com/snapcast/snapcast/issues/1545) |
| TCP-Quellen im Client-Modus brauchen eine IP-Adresse | Hostnamen gehen auch | [#1119](https://github.com/snapcast/snapcast/issues/1119), [#1052](https://github.com/snapcast/snapcast/issues/1052) |
| Beendete `process`-Quellen bleiben als Zombies zurück | Sie werden aufgeräumt und notfalls hart beendet | [#1547](https://github.com/snapcast/snapcast/issues/1547), [PR 1548](https://github.com/snapcast/snapcast/pull/1548) von @ettom |
| librespot protokolliert immer ausführlich | `params=--quiet` wirkt | [#1292](https://github.com/snapcast/snapcast/issues/1292) |
| Die Passwortprüfung verrät Zeitinformationen | Vergleich mit konstanter Laufzeit | [#1469](https://github.com/snapcast/snapcast/issues/1469), [PR 1573](https://github.com/snapcast/snapcast/pull/1573) von @olorin |
| Der Dienst startet nach dem Wechsel vom Debian-Paket nicht | Das Paket korrigiert den Besitzer des Datenordners | [#1253](https://github.com/snapcast/snapcast/issues/1253) |
| Der Client stürzt ab, wenn PulseAudio getrennt wird, z. B. nach dem Standby | PulseAudio wird in der richtigen Reihenfolge beendet | [#1489](https://github.com/snapcast/snapcast/issues/1489), [PR 1542](https://github.com/snapcast/snapcast/pull/1542) von @BrianHeeseIs |
| Nach einem Neustart des Servers ist die Wiedergabe nicht synchron | Der Client verwirft beim Neuverbinden alte Zeitmessungen | [PR 1572](https://github.com/snapcast/snapcast/pull/1572) von @Carl-Maxwell |
| ALSA erholt sich nicht von Lücken im Stream | Kurze Lücken werden mit Stille gefüllt, nach Fehlern wird das Gerät neu geöffnet | [#1555](https://github.com/snapcast/snapcast/issues/1555), [PR 1556](https://github.com/snapcast/snapcast/pull/1556) von @NaturalDevCR |
| Eine TCP-Quelle ist blockiert, wenn der Sender verschwindet | Die neueste Verbindung ersetzt die vorherige, tote werden erkannt | [#1480](https://github.com/snapcast/snapcast/issues/1480), [#1553](https://github.com/snapcast/snapcast/issues/1553), [PR 1481](https://github.com/snapcast/snapcast/pull/1481) von @NaturalDevCR |
| Pausierte PipeWire-Quellen gelten weiter als laufend | Sie werden auf inaktiv gesetzt | [PR 1537](https://github.com/snapcast/snapcast/pull/1537) von @CirrusNeptune |
| Der Server kann abstürzen, wenn ein Stream mit Steuerskript entfernt wird, z. B. durch Music Assistant | Das Steuerskript wird vorher vollständig beendet | [PR 1588](https://github.com/snapcast/snapcast/pull/1588) |
| Beendete Steuerverbindungen stehen als Fehler im Log, ohne Angabe der Gegenstelle | Das Log nennt die Adresse der Gegenstelle, ein normales Trennen ist kein Fehler mehr | [#1566](https://github.com/snapcast/snapcast/issues/1566), [PR 1567](https://github.com/snapcast/snapcast/pull/1567) von @NaturalDevCR |
| Mit PipeWire geht die Soundkarte nie in den Ruhezustand | Der Client pausiert den Stream nach 5 s ohne Ton, `idle_threshold_ms` ändert die Zeit | [PR 1526](https://github.com/snapcast/snapcast/pull/1526) von @jagerman |
| Mit PulseAudio und `--mixer hardware` spielt der Client nach einer Pause mit der alten Lautstärke oder bleibt nach dem Aufheben der Stummschaltung still | Der Client setzt beim Neuverbinden die aktuelle Lautstärke. Stummgeschaltet wird über den Schalter von PulseAudio statt über Lautstärke 0 | [#1512](https://github.com/snapcast/snapcast/issues/1512), [#1161](https://github.com/snapcast/snapcast/issues/1161) |
| Mit bluealsa und `--mixer hardware` stürzt der Client ab oder ignoriert Lautstärkeänderungen am Gerät | Mixer mit mehreren Ereignisquellen werden unterstützt | [#1317](https://github.com/snapcast/snapcast/issues/1317) |
| PipeWire-Quellen verlieren den Ton, wenn der Player den Titel wechselt oder pausiert, oder wenn PipeWire neu startet | Der Knoten wird nicht pausiert, die Zeit wird nach Lücken zurückgesetzt, und der Stream verbindet sich neu | [PR 1505](https://github.com/snapcast/snapcast/pull/1505) von @delacor |
| PipeWire-Quellen mit 24 Bit werden im falschen Format gelesen | Das Format mit 4 Byte je Wert wird angemeldet, wie im Client | |

## Neue Funktionen

| Funktion | So geht es | Issue |
|---|---|---|
| Namen eines Clients beim Start festlegen | `snapclient --hostID Kueche`, ein in der App vergebener Name hat Vorrang | [#1283](https://github.com/snapcast/snapcast/issues/1283), [PR 1579](https://github.com/snapcast/snapcast/pull/1579) von @NaturalDevCR |
| Startlautstärke je Client | `snapclient --initial-volume 30`, gilt, wenn der Server den Client noch nicht kennt | [#1288](https://github.com/snapcast/snapcast/issues/1288) |
| Lautstärke schrittweise ändern | `"volume":{"delta":-5}` in [`Client.SetVolume`](json_rpc_api/control.md#clientsetvolume) | [#626](https://github.com/snapcast/snapcast/issues/626) |
| Position und Titellänge bei AirPlay | Automatisch | [PR 1557](https://github.com/snapcast/snapcast/pull/1557) von @olekristensen |
| HTTPS mit selbst erstelltem oder eigenem Zertifikat | [Einrichtung](configuration.md#https) (englisch) | |
| Music Assistant mit eigenem Snapserver: Titel, Cover und Steuerung | [Einrichtung](player_setup.md#music-assistant) (englisch) | |
| Streams umbenennen | [`Stream.SetName`](json_rpc_api/control.md#streamsetname) (englisch) | |
| MPD: Partition auswählen | `meta_mpd.py --partition=<Name>` | [#1522](https://github.com/snapcast/snapcast/issues/1522), [PR 1525](https://github.com/snapcast/snapcast/pull/1525) von @davidgrillwatson |
| MPD: Cover aus der eigenen Musiksammlung | Automatisch, im Internet wird nur gesucht, wenn keins vorhanden ist | [#1529](https://github.com/snapcast/snapcast/issues/1529) |

**Mitwirkende**

Dieser Fork sammelt keine Spenden. Wer Snapcast unterstützen möchte, kann Johannes Pohl, dem Entwickler des Originalprojekts, über [PayPal](https://www.paypal.me/badaix) etwas spenden.

Danke an alle, deren Arbeit in diesem Fork steckt:

- **Originalprojekt:** [Johannes Pohl](https://github.com/badaix) und [alle Mitwirkenden von Snapcast](https://github.com/snapcast/snapcast/graphs/contributors)
- **Code:** [NaturalDevCR](https://github.com/NaturalDevCR) ([PR 1481](https://github.com/snapcast/snapcast/pull/1481), [PR 1556](https://github.com/snapcast/snapcast/pull/1556), [PR 1579](https://github.com/snapcast/snapcast/pull/1579), [PR 1567](https://github.com/snapcast/snapcast/pull/1567)), [BrianHeeseIs](https://github.com/BrianHeeseIs) ([PR 1542](https://github.com/snapcast/snapcast/pull/1542)), [Carl-Maxwell](https://github.com/Carl-Maxwell) ([PR 1572](https://github.com/snapcast/snapcast/pull/1572)), [CarlosDerSeher](https://github.com/CarlosDerSeher) ([PR 1576](https://github.com/snapcast/snapcast/pull/1576)), [CirrusNeptune](https://github.com/CirrusNeptune) ([PR 1537](https://github.com/snapcast/snapcast/pull/1537)), [davidgrillwatson](https://github.com/davidgrillwatson) ([PR 1525](https://github.com/snapcast/snapcast/pull/1525)), [dschrempf](https://github.com/dschrempf) ([PR 1550](https://github.com/snapcast/snapcast/pull/1550)), [ettom](https://github.com/ettom) ([PR 1548](https://github.com/snapcast/snapcast/pull/1548)), [olekristensen](https://github.com/olekristensen) ([PR 1557](https://github.com/snapcast/snapcast/pull/1557)), [olorin](https://github.com/olorin) ([PR 1573](https://github.com/snapcast/snapcast/pull/1573))
- **Fehlersuche:** [ronluna](https://github.com/ronluna) fand Ursache und Lösung für das Hängen mit PipeWire ([#1516](https://github.com/snapcast/snapcast/issues/1516)), [zagi988](https://github.com/zagi988) den entscheidenden Fehlercode beim Windows-Absturz ([#856](https://github.com/snapcast/snapcast/issues/856)), [borine](https://github.com/borine) die Ursache der fehlenden Lautstärkeänderungen mit bluealsa ([#1317](https://github.com/snapcast/snapcast/issues/1317))
- **Meldungen und Ideen:** [alexyao2015](https://github.com/alexyao2015) ([#1472](https://github.com/snapcast/snapcast/issues/1472)), [b2ag](https://github.com/b2ag) ([#1198](https://github.com/snapcast/snapcast/issues/1198)), [Cabanon](https://github.com/Cabanon) ([#1455](https://github.com/snapcast/snapcast/issues/1455)), [cbrenberg](https://github.com/cbrenberg) ([#1545](https://github.com/snapcast/snapcast/issues/1545)), [chatziko](https://github.com/chatziko) ([#1161](https://github.com/snapcast/snapcast/issues/1161)), [dschrempf](https://github.com/dschrempf) ([#1516](https://github.com/snapcast/snapcast/issues/1516)), [emiham](https://github.com/emiham) ([#1529](https://github.com/snapcast/snapcast/issues/1529)), [gerroon](https://github.com/gerroon) ([#856](https://github.com/snapcast/snapcast/issues/856)), [Jacob-Bishop](https://github.com/Jacob-Bishop) ([#1283](https://github.com/snapcast/snapcast/issues/1283)), [leodurandfr](https://github.com/leodurandfr) ([#1570](https://github.com/snapcast/snapcast/issues/1570)), [Matthijsy](https://github.com/Matthijsy) ([#1317](https://github.com/snapcast/snapcast/issues/1317)), [MichaelUray](https://github.com/MichaelUray) ([#1253](https://github.com/snapcast/snapcast/issues/1253)), [mill1000](https://github.com/mill1000) ([#1288](https://github.com/snapcast/snapcast/issues/1288)), [Mohamed-Goma-MG](https://github.com/Mohamed-Goma-MG) ([#1535](https://github.com/snapcast/snapcast/issues/1535)), [ncsufan8628](https://github.com/ncsufan8628) ([#1292](https://github.com/snapcast/snapcast/issues/1292)), [niklasdoerfler](https://github.com/niklasdoerfler) ([#1046](https://github.com/snapcast/snapcast/issues/1046)), [Omar007](https://github.com/Omar007) ([#1119](https://github.com/snapcast/snapcast/issues/1119)), [Orestos](https://github.com/Orestos) ([#1568](https://github.com/snapcast/snapcast/issues/1568)), [rettier-claudi](https://github.com/rettier-claudi) ([#1569](https://github.com/snapcast/snapcast/issues/1569)), [rugarci](https://github.com/rugarci) ([#626](https://github.com/snapcast/snapcast/issues/626)), [Ryoya15](https://github.com/Ryoya15) ([#1581](https://github.com/snapcast/snapcast/issues/1581)), [skyslasher](https://github.com/skyslasher) ([#1045](https://github.com/snapcast/snapcast/issues/1045)), [skytux](https://github.com/skytux) ([#1553](https://github.com/snapcast/snapcast/issues/1553)), [tremby](https://github.com/tremby) ([#1489](https://github.com/snapcast/snapcast/issues/1489), [#1512](https://github.com/snapcast/snapcast/issues/1512)), [typhoon2099](https://github.com/typhoon2099) ([#1052](https://github.com/snapcast/snapcast/issues/1052)), [yangsongx](https://github.com/yangsongx) ([#995](https://github.com/snapcast/snapcast/issues/995)), [jagerman](https://github.com/jagerman) ([PR 1526](https://github.com/snapcast/snapcast/pull/1526)), [delacor](https://github.com/delacor) ([PR 1505](https://github.com/snapcast/snapcast/pull/1505))

Pakete für Debian 13, Debian 12 und Ubuntu 24.04 (amd64 und arm64) und den Client für Windows (amd64) gibt es auf der [Release-Seite dieses Forks](https://github.com/SupperCraft5000/snapcast/releases), für andere Systeme muss er [selbst gebaut](build.md) werden.
Probleme mit dieser Version bitte nicht beim Originalprojekt melden.

## Mithelfen

Dieser Fork hängt im Moment an einer Person, deshalb suchen wir **Maintainer und Tester**. Jeder Code durchläuft vor der Übernahme automatische Tests und eine Sicherheitsprüfung, auch der von Maintainern. [So kannst du mitmachen](maintainers.de.md)
