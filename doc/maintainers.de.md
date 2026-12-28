# Maintainer

[English](../MAINTAINERS.md)

Das gilt für den [Fork von SupperCraft5000](https://github.com/SupperCraft5000/snapcast), nicht für das Originalprojekt.

## Maintainer gesucht

Im Moment hängt dieser Fork an einer Person. Wir suchen Leute, die regelmäßig mithelfen möchten, zum Beispiel

- Pull Requests prüfen und testen
- Pakete auf echten Geräten testen (Debian, Ubuntu, Raspberry Pi, Windows)
- Fragen und Fehlermeldungen beantworten
- C++, Python oder die [Weboberfläche](https://github.com/SupperCraft5000/snapweb)

Du musst nicht alles können. Öffne einfach ein [Issue](https://github.com/SupperCraft5000/snapcast/issues) und schreib, was du gern machen möchtest.

So wirst du Maintainer:

1. Hilf zuerst bei einigen Pull Requests, Prüfungen oder Tests mit.
2. Danach kannst du das Recht bekommen, Änderungen zu prüfen und zu übernehmen. Rechte gibt es schrittweise und nur so weit, wie sie nötig sind.
3. Für dein GitHub-Konto ist die Zwei-Faktor-Anmeldung Pflicht.
4. Rechte, die sechs Monate nicht genutzt werden, werden entfernt. Du kannst sie jederzeit wiederbekommen.

## Regeln für jeden Code

Niemand soll unbemerkt Schadcode einschleusen können. Deshalb gelten diese Regeln für **alle, auch für Maintainer**:

1. **Nur über Pull Requests.** Niemand lädt direkt nach `develop` hoch.
2. **Vier Augen.** Jemand anderes als der Autor muss die Änderung prüfen und freigeben. Neue Commits brauchen eine neue Freigabe.
3. **Alle Prüfungen müssen bestanden sein:** die [Tests](../.github/workflows/test.yml) mit Speicherprüfung und die [Sicherheitsprüfung](../.github/workflows/security.yml), die nach bekannten Arten von Sicherheitslücken sucht.
4. **Heikle Bereiche muss der Besitzer freigeben:** Bauanweisungen, Pakete, Installationsskripte, Plug-ins sowie Anmeldung und Rechte. Siehe [CODEOWNERS](../.github/CODEOWNERS).
5. **Alles muss lesbar sein.** Erlaubt sind nur Text und Bilder. Programme, Bibliotheken, Archive und versteckte Zeichen werden [automatisch abgelehnt](../.github/check_files.py), noch vor der weiteren Sicherheitsprüfung. Verschleierter Code wird nicht angenommen. Neue Abhängigkeiten und Downloads brauchen eine Begründung und eine feste Version.
6. **Releases baut nur GitHub** aus dem geprüften Code, nie ein privater Rechner. Zu jedem Release gibt es Prüfsummen.

**Ausnahme:** Solange es nur einen Maintainer gibt, kann niemand anderes seine Änderungen freigeben. Bis dahin darf der Besitzer ohne zweite Person übernehmen. Mit dem zweiten Maintainer endet diese Ausnahme.

Automatische Prüfungen finden viele Fehler, aber nicht jeden versteckten Angriff. Am wichtigsten ist deshalb die Prüfung durch eine zweite Person.

### Worauf beim Prüfen zu achten ist

- Macht die Änderung nur das, was in der Beschreibung steht?
- Gibt es neue Netzwerkverbindungen, Downloads, gestartete Programme oder Dateizugriffe? Sind sie nötig?
- Werden Daten aus dem Netzwerk geprüft, bevor sie verwendet werden?
- Werden Bauanweisungen oder Tests geändert oder abgeschaltet?
- Wenn etwas unklar ist: nachfragen und nicht freigeben.

## Sicherheitslücke melden

Bitte kein öffentliches Issue öffnen, siehe [SECURITY.md](../SECURITY.md) (englisch).
