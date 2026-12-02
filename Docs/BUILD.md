# Build, Start, Test

## Voraussetzungen
- Windows 10/11, Visual Studio 2022 (Workload „Spieleentwicklung mit C++“, MSVC v143, Windows SDK 10.0.22621+)
- Unreal Engine 5.8.4 (Epic Games Launcher). Andere 5.x: Rechtsklick `Horizon.uproject` → *Switch Unreal Engine version*.
- Optional: CMake ≥ 3.20 für die engine-unabhängigen Tests.

## Erster Start
1. Rechtsklick `Horizon.uproject` → *Generate Visual Studio project files*.
2. `Horizon.sln` öffnen, Konfiguration **Development Editor | Win64**, Projekt `Horizon` starten (F5).
3. Editor startet mit `/Engine/Maps/Entry` → **Play** → Hauptmenü.
   Hinweis: Die Spielwelt (Insel, Licht, Wasser, Input, UI) wird vollständig zur Laufzeit erzeugt; es werden keine `.uasset`-Dateien benötigt.

### Spielschleife (Vertical Slice)
Sammeln (**E**: Holz, Stein, Fasern, Beeren) → **B** Werkbank bauen → an der Werkbank (**E**) Bretter und Steinwerkzeuge herstellen,
Seil per Hand (**C**) → Plattformen, Wände, Hütte, Laternen. Die Lagerkiste (**E**) ist das gemeinsame Siedlungslager aller Spieler;
Bauen und Herstellen nehmen fehlendes Material automatisch daraus. Steinaxt/-spitzhacke im Rucksack: +2 Ertrag pro Schlag.
Ein Tag dauert 24 Minuten (*Horizon Game Data → DayLengthMinutes*, 0 = Zeit anhalten); Uhrzeit und Lager werden mitgespeichert.

## 3D-Assets aus Blender
Die Low-Poly-Assets (Palmen, Laubbäume, Felsen, Büsche, Schilf, Gras, Blumen, Hütte, Boden, Wand, Kiste, Werkbank, Lagerfeuer, Laterne) entstehen vollständig per Skript.
1. Nur bei Änderungen an den Assets neu erzeugen (Blender 4.2+ im PATH). Fertige Exporte liegen bereits in `Art/Export/`:
```bash
blender --background --python Tools/Blender/build_assets.py
```
   Optional mit Kontaktbogen zur Kontrolle: `-- --preview Art/Preview`; einzelne Assets: `-- --only SM_Palm_A SM_Hut_A`.
   Stil-Kontrolle als komplette Insel-Szene (Cycles, ca. 1 Min. auf der CPU):
```bash
blender --background --python Tools/Blender/render_lookdev.py -- --out lookdev.png
```
2. In Unreal: *Tools → Execute Python Script* → `Tools/Unreal/import_horizon_assets.py` (importiert nach `/Game/Horizon/Meshes`, mit Kollision, Vertexfarben und LODs).
3. `Tools/Unreal/create_horizon_materials.py` ausführen (Stylized, Foliage mit Wind, Glühen für Laternen/Feuer, Wasser).
4. Starten: Ressourcen, Gebäude und Bodenbewuchs nutzen automatisch die neuen Meshes. Fehlen sie, laufen die Platzhalter aus Grundformen weiter.
5. Nach Änderungen an Material-Slots: `python3 Tools/Content/generate_game_data.py` (liest `Art/Export/manifest.json`).

## Spielercharakter aus Blender
Modularer Stilcharakter (Körper mit Statur-Morph, 4 Kopfformen, je 4 Augen/Nasen/Münder, 8 Frisuren, 4 Outfits, 3 Schuhe, 5 Accessoires) und 11 Animationen (Idle, Gehen, Rennen, Sprinten, Springen, Fallen, Landen, Schwimmen, Holzhacken, Hämmern, Winken). Skelett mit UE5-Mannequin-Knochennamen.
1. Nur bei Änderungen neu erzeugen (Exporte liegen in `Art/Export/Character/`):
```bash
blender --background --python Tools/Blender/build_character.py -- --preview Art/Preview
```
2. In Unreal: `Tools/Unreal/import_horizon_character.py` ausführen → `/Game/Horizon/Characters`.
3. Spielen: Charakter-Editor und Spielfigur nutzen automatisch die neuen Teile, die Animationslogik (`UHorizonAnimInstance`, ohne Animation Blueprint) mischt nach Tempo, Sprung/Fall/Landung, Schwimmen und Aktionen. Winken: **V**.
4. Steht die Figur verdreht oder zu hoch/tief: *Project Settings → Horizon Character → MeshYaw / MeshZ*.
5. AAA-Bewegungen später: Epics kostenloses *Game Animation Sample* per IK-Retargeter auf `SKM_Body_Skeleton` übertragen (gleiche Knochennamen) und die Clips in *Horizon Character* eintragen.

## Look & Materialien (einmalig)
1. Editor öffnen → *Tools → Execute Python Script* → `Tools/Unreal/create_horizon_materials.py`.
2. Erzeugt `/Game/Horizon/Materials/M_HorizonStylized`, `M_HorizonFoliage`, `M_HorizonEmissive` und `M_HorizonWater`. Das Spiel nutzt sie automatisch: matte Stylized-Oberflächen und transparentes Tiefenwasser mit Schaum. Ohne die Assets laufen engine-eigene Fallbacks (Farbbänder).
3. Farben, Licht, Wolken und Post-Processing: *Project Settings → Game → Horizon Look*.
4. Props/Gebäude (Platzhalter aus Grundformen): `Tools/Content/generate_game_data.py` bearbeiten → ausführen → schreibt `Config/DefaultGame.ini`.

## Multiplayer lokal testen
- Editor → Play-Optionen: *Number of Players* = 3, *Net Mode* = **Play Standalone**, *Run Under One Process* = aus.
- Instanz 1: *Mehrspieler: Welt hosten* → Welt wählen. Instanz 2/3: *Mehrspieler: Beitreten* → `127.0.0.1` → Verbinden.
- Reconnect-Test: Client-Fenster schließen, neu starten, beitreten → Position und Inventar sind wiederhergestellt.
- Mehrere Instanzen auf einem PC teilen sich das Profil; der Server vergibt dann eindeutige IDs nach Beitrittsreihenfolge (`<id>#2`).
- LAN/Internet: Host-Adresse steht im Pause-Menü. Internet ohne Steam benötigt UDP-Port 7777 Weiterleitung.

## Steam aktivieren (Release / Einladungen)
`Config/DefaultEngine.ini`:
```ini
[OnlineSubsystem]
DefaultPlatformService=Steam
[OnlineSubsystemSteam]
bEnabled=true
SteamDevAppId=<eigene AppId>
[/Script/Engine.GameEngine]
!NetDriverDefinitions=ClearArray
+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SteamSockets.SteamSocketsNetDriver",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")
```
Steam-Client muss laufen. Spieler-IDs wechseln dann automatisch auf Steam-IDs (`STEAM_…`).

## Tests
Engine-unabhängiger Persistenz-Kern (Container, CRC, Atomic Write, Backup, Recovery, Versionierung):
```bash
cmake -S Tests -B Build/Tests && cmake --build Build/Tests && ctest --test-dir Build/Tests --output-on-failure
```

## Speicherorte
| Build | Pfad |
|---|---|
| Editor | `<Projekt>/Saved/SaveGames/Horizon/` |
| Paket (Windows) | `%LOCALAPPDATA%/Horizon/Saved/SaveGames/Horizon/` |

`Worlds/<WorldId>/world.hzs` (+ `.bak1–3`, `.v<N>.premigration`, `.corrupt`) · `Profiles/<ProfileId>.hzp`

## Paketieren
*Platforms → Windows → Package Project* (Shipping). `DirectoriesToAlwaysCook` und `MapsToCook` sind gesetzt, damit zur Laufzeit referenzierter Engine-Content mitgeliefert wird.
