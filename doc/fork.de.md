# Änderungen in diesem Fork

[English](../README.md#changes-in-this-fork)

Inoffizieller Fork von [snapcast/snapcast](https://github.com/snapcast/snapcast) mit zusätzlichen Fehlerbehebungen, Stand `develop` vom 2. Dezember 2026.
Die Änderungen am Server wurden noch nicht im laufenden Betrieb getestet.

![Snapcast](img/hero.jpg)

| Problem | Lösung | Issue |
|---|---|---|
| Nach einem Stromausfall kann `server.json` leer sein, alle Clients starten mit 100 % Lautstärke | Die Datei wird erst vollständig geschrieben und dann ausgetauscht. Geht das nicht (z. B. einzeln in einen Container eingebundene Datei), wird sie wie bisher überschrieben | [#1569](https://github.com/snapcast/snapcast/issues/1569) |
| Ein langsamer Datenträger hält beim Speichern Audio und Zeitabgleich aller Clients an | Gespeichert wird in einem eigenen Thread, Statusabfragen lösen kein Speichern mehr aus | [#1570](https://github.com/snapcast/snapcast/issues/1570) |
| `tcp://[::1]:1704` wird nicht verstanden | IPv6-Adressen in eckigen Klammern werden unterstützt | [#1472](https://github.com/snapcast/snapcast/issues/1472) |
| Ein TCP-Stream kann nicht auf `[::]` lauschen | Gleiche Korrektur, z. B. `tcp://[::]:4953?name=test&mode=server` | [#1198](https://github.com/snapcast/snapcast/issues/1198) |
| Der Windows-Client stürzt bei Verbindung über IPv6 ab | Die MAC-Adresse wird auch bei IPv6 gefunden | [#1581](https://github.com/snapcast/snapcast/issues/1581) |

Fertige Pakete dieses Forks gibt es nicht, er muss [selbst gebaut](build.md) werden.
Probleme mit dieser Version bitte nicht beim Originalprojekt melden.
