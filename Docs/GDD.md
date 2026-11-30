# HORIZON – Islands of Tomorrow · Game Design Document

Version 0.1 · Status: Pre-Production · Engine: Unreal Engine 5.6+ · Plattform: Windows (Steam)

## 1. Vision

Cozy Sandbox-Builder mit Tycoon-Tiefe: aus einer verlassenen Insel wird eine Siedlung, ein Archipel, eine Raumfahrtnation, eine interplanetare Zivilisation. Kein Survival-Shooter. Kern: **Kreativität, Aufbau, Fortschritt, Entdeckung – allein oder mit bis zu 3 Freunden.**

Design-Säulen

| Säule | Bedeutung | Prüffrage für jedes Feature |
|---|---|---|
| Stolz auf das Eigene | Gebäude, Charakter, Flotte gehören dem Spieler | Lässt es den Spieler etwas *Eigenes* gestalten? |
| Sichtbarer Fortschritt | Jede Stunde verändert die Welt sichtbar | Sieht man das Ergebnis in der Welt? |
| Gemütliche Neugier | Gefahr existiert, Stress ist optional | Kann man es auch entspannt spielen? |
| Heimat bleibt Herz | Heimatinsel bleibt bis zum Endgame relevant | Stärkt es die Heimatinsel oder entwertet es sie? |
| Gemeinsam besser | Koop multipliziert, Solo bleibt vollwertig | Funktioniert es mit 1 *und* 4 Spielern? |

Abgrenzung: keine Übernahme von Modellen, Namen, Marken, UI oder Artstyles anderer Spiele. Eigenständige Identität über Artstyle „Tomorrow-Punk“ (s. §10) und das Inselring-/Orbit-Progressionsmodell.

## 2. Welt & Setting

- Die „Flut“ – ein globales Ereignis, ausgelöst durch die Fehlfunktion uralter Klima-Monolithen („Wächtersteine“) – hat Kontinente versenkt.
- Menschen leben auf Inseln, Flößen, Ruinenstädten. Die Wächtersteine sind zugleich Schlüssel zur Raumfahrt: sie sind Relikte einer früheren, raumfahrenden Zivilisation.
- Tonalität: hoffnungsvoll, farbenfroh, leicht magisch (biolumineszente Riffe, schwebende Himmelsinseln, leuchtende Ruinen).
- Roter Faden: Wächtersteine reaktivieren → Meeresspiegel stabilisieren → Herkunft der Erbauer im All finden.

## 3. Core Loop

```
Erkunden → Sammeln → Herstellen → Bauen → Bewohner gewinnen → Produktion automatisieren
     ↑                                                                      ↓
     └──────── neue Technologien / Baupläne / Regionen freischalten ←───────┘
```

- **Minuten-Loop:** Ressourcen abbauen, craften, platzieren.
- **Stunden-Loop:** Produktionsketten, Bewohnerbedürfnisse, Expeditionen.
- **Langzeit-Loop:** Entwicklungsstufen 1–5, Zivilisationsstufe, Sternensystem.

## 4. Progression – fünf Stufen

| Stufe | Name | Schlüssel-Unlock | Neue Systeme | Heimatinsel-Rolle |
|---|---|---|---|---|
| 1 | Heimatinsel | Start | Sammeln, Crafting, Bauen, erste Bewohner, Lager, Werkstatt | Gründung |
| 2 | Archipel | Werft + Floß → Schiff | Schiffe, Handelsrouten, Inselbesiedlung, Forschung | Hauptstadt, Werft, Forschungszentrum |
| 3 | Raumfahrt | Startrampe + reaktivierter Wächterstein | Raketen, Orbitstation, Asteroidenabbau, Mond | Raumhafen, Mission Control |
| 4 | Planeten | Interplanetarer Antrieb | Außenposten, Planetenbiome, Xeno-Flora/Fauna, Terraforming-Forschung | Zentrale Forschung, Bevölkerungsquelle |
| 5 | Sternensystem | Sprungtor-Relikt | Interplanetare Logistik, Weltraumfabriken, Großschiffe | Kapitol (Zivilisationsboni, Endgame-Monumente) |

Heimatinsel-Relevanzregeln (verbindlich):
1. Kapitolgebäude (Rathaus → Kapitol) existiert nur dort und skaliert globale Boni.
2. Bewohner-Nachwuchs und Ausbildung (Spezialisten) entstehen primär dort.
3. Endgame-Monumente benötigen Heimatinsel-Grundfläche.

### 4.1 Inseltypen (Stufe 2)

| Typ | Ressourcen | Gefahr/Besonderheit |
|---|---|---|
| Dschungel | Hartholz, Früchte, Kautschuk | dichter Bewuchs, Höhlen |
| Koralle | Kalk, Perlen, Algen | Unterwasser-Biome, Tauchen |
| Vulkan | Erz, Schwefel, Obsidian | Lavaströme, Wärmeenergie |
| Eis | Eis, Kristalle, Fischöl | Kälte-Bedürfnis, Polarlicht-Ruinen |
| Ruinen | Schrott, Elektronik, Baupläne | Rätsel, Wächterstein-Fragmente |
| Himmel | Aerogel, Windkristalle | erreichbar per Gleiter/Ballon, Schwebeplattformen |

### 4.2 Planeten (Stufe 4)

Wasser-, Eis-, Wüsten-, Dschungel-, Vulkanplanet, Mond, Gasriese (nur Orbitalabbau via Stationen). Jeder Planet: 2–3 Biome, 3–5 Exklusivressourcen, 1 Umweltgefahr (Kälte, Hitze, Strahlung, Druck, Sauerstoff), 1 Alien-Ruinenkomplex.

## 5. Aufbau & Tycoon

### 5.1 Bau-System
- Modi: **Raster** (Standard 100 cm, gebäudespezifisch überschreibbar) und **Frei** (Feinpositionierung, Rotation in 15°-Schritten / frei mit Modifier).
- Ablauf: Bauplan wählen → Geisterobjekt (grün = gültig, rot = ungültig + Grund) → bestätigen → Kosten werden abgezogen → Bau.
- Aktionen: Platzieren, Drehen, Verschieben, Entfernen (50 % Rückerstattung), Verbessern (Stufe I–III), Dekorieren (Farb-/Materialslots, Deko-Sockel).
- Validierung: Kollision, Untergrund (Neigung, Wasser), Kosten, Zone (Insel-Besitz), im Multiplayer immer serverseitig.

### 5.2 Gebäudekategorien
Wohnen · Produktion · Lager · Handel (Geschäfte, Restaurants) · Forschung · Infrastruktur (Wege, Stege, Häfen) · Energie · Raumfahrt (Startrampe, Station, Hangar) · Außenposten · Deko.

### 5.3 Ressourcen & Produktionsketten

Basis: Holz, Stein, Fasern, Nahrung, Wasser · Stufe 2: Metall, Glas, Stoff, Werkzeug · Stufe 3: Energie, Elektronik, Treibstoff, Legierungen · Stufe 4–5: planetare Exoten (Kryo-Eis, Solarsand, Xeno-Harz, Helium-3, Plasmakristall).

Beispielkette:
```
Holz → Sägewerk → Bretter ─┐
Erz → Schmelze → Metall ───┼→ Werft → Schiffsrumpf → Schiff
Fasern → Weberei → Segel ──┘
Metall + Elektronik → Raumfahrtwerk → Triebwerk → Rakete
```

Wirtschaftsregeln: jede Produktion hat Input, Output, Zykluszeit, Arbeiterbedarf, Energiebedarf. Engpässe werden im Wirtschafts-UI visualisiert (Flussdiagramm + Bilanz/Minute). Geld („Muscheln“ → später „Credits“) entsteht über Geschäfte, Handel und Aufträge, nie über Grind.

## 6. Bewohner (NPC)

- Zuzug abhängig von Attraktivität (Wohnraum, Nahrung, Wasser, Sicherheit, Freizeit, Arbeit).
- Jeder Bewohner: Name, Aussehen (gleiches Modularsystem wie Spielercharakter), Bedürfnisse, Beruf, Zufriedenheit, Beziehungen (Freundschaft/Familie → Nachwuchs, Stimmungsboni).
- Berufe besetzen Produktionsgebäude; Spezialisten (Ingenieur, Pilot, Forscherin) über Ausbildung.
- Umzug auf andere Inseln/Planeten über Wohnraum + Transportverbindung.
- Simulation in 3 Detailstufen (s. TDD §7): sichtbar = volle KI, Insel geladen = vereinfachte Agenten, entfernt = statistische Simulation.

## 7. Third-Person-Gameplay

Bewegung: Gehen, Rennen, Sprinten, Springen, Klettern (markierte Kanten + Ranken), Schwimmen, Tauchen (Sauerstoff), Gleiten (Gleitschirm ab Stufe 1 Ende), Interagieren. Später: Boote, Fahrzeuge, Raumschiffe, Raumanzug, Schwerelosigkeit (6DoF-Jetpack).

Steuerung: Maus/Tastatur und Controller gleichwertig, frei belegbar. Kamera: Schulterkamera mit Kollisionsfeder, im Baumodus erhöhter Überblick.

Kampf: optional, fähigkeitsbasiert (Werkzeuge als Waffen, Betäuber, Schilde), primär in Bossgebieten und Ruinen. Kein Fokus auf Schusswaffen. Friedlicher Modus pro Welt einstellbar.

## 8. Erkundung

Höhlen, Ruinen, Schiffswracks, Unterwassergebiete, verlassene Forschungsstationen, Alien-Ruinen, Ressourcenfelder, Bossgebiete (Wächter-Konstrukte). Belohnungen: Baupläne, Technologiepunkte („Erkenntnisse“), seltene Ressourcen, Kosmetik, Lore-Fragmente. Karte mit Nebel des Unbekannten, Markierungen teilen im Koop.

## 9. Raumfahrt

- Modulare Schiffe: Antrieb, Cockpit, Tank, Fracht, Wohnen, Forschung, Energie, Waffen (Defensiv), Hangar. Module auf Raster-Snap-Punkten, Werte aggregiert (Masse, Schub, Delta-v, Reichweite, Fracht).
- Flug: zugängliche Arcade-Physik mit optionaler Assistenz; Orbit-Ansicht als Karte (Patched-Conics vereinfacht, kein Simulationszwang).
- Stationen: gleiches Bausystem wie Inseln in Schwerelosigkeitsvariante.
- Interplanetare Logistik: automatisierte Frachtrouten wie Handelsrouten in Stufe 2 (konsistente Mechanik).

## 10. Artstyle – „Tomorrow-Punk“

Stylisiert, warm, sauber: abgerundete Silhouetten, handgemalte Farbverläufe auf PBR-Basis, starke Farbpalette (Lagunentürkis, Korallenrot, Sonnengelb, Abendviolett), Kontrast durch Licht statt durch Detailrauschen. Technik ab Stufe 3 im „Retrofuturismus mit Naturmaterialien“ (Holz + Messing + Glas). Charaktere: proportional leicht stilisiert (Kopf 1:6.5), ausdrucksstarke Gesichter.

## 11. Charakter-Editor

Geschlecht (männlich/weiblich/divers) ist **reine Identität** (Anrede, Pronomen in Texten). Körper, Stimme, Kleidung sind unabhängig wählbar; keinerlei Gameplay-Unterschiede.

Anpassbar: Körperbau, Größe (90–110 %), Gesichtsform, Augen, Nase, Mund, Hautton, Frisur, Haarfarbe, Augenfarbe, Oberteil, Schuhe, Accessoire, Stimme (Typ + Tonhöhe), Name. Später: Raumanzüge, Helme, freischaltbare Kosmetik. Details: TDD §6.

## 12. Multiplayer

1–4 Spieler, Host-basierter Koop, gemeinsamer Weltfortschritt, gemeinsame Bauwerke und Ressourcen, individuelle Charaktere. Rejoin jederzeit mit Position und Inventar. Details: TDD §5.

## 13. Speichern

Jederzeit speichern und exakt weiterspielen – Singleplayer und Multiplayer. Manuell, Autosave (5/10/15 min, aus), beim Verlassen und Schließen. Mehrere Welten, Backups, Versionierung. Details: TDD §4.

## 14. UI/UX-Grundsätze

- Ein visuelles System: abgerundete Glas-Panels, Akzentfarbe Türkis, klare Typo, große Trefferflächen.
- Controller-first-Navigation, jede Aktion mit Tastenhinweis.
- Barrierearm: Textskalierung, Farbenblind-Paletten, Untertitel, Hold-to-Toggle-Optionen, Kamerawackeln aus.
- Feedback: jede Aktion hat Ton + Animation + Text.

## 15. Monetarisierung & Release

Premium-Kauf auf Steam, keine Mikrotransaktionen. Early Access nach Stufe 2 möglich. Kosmetik nur spielerisch freischaltbar.

## 16. Erfolgsmetriken (Vertical Slice)

- Neue Spieler bauen innerhalb von 10 Minuten ihr erstes Gebäude.
- 0 verlorene Spielstände in 100 Save/Load- und 50 Disconnect-Testzyklen.
- 60 FPS auf GTX 1060 / RX 580 bei „Medium“, 1080p.
