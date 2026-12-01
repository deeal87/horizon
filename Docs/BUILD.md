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

## Look & Materialien (einmalig)
1. Editor öffnen → *Tools → Execute Python Script* → `Tools/Unreal/create_horizon_materials.py`.
2. Erzeugt `/Game/Horizon/Materials/M_HorizonStylized` und `M_HorizonWater`. Das Spiel nutzt sie automatisch: matte Stylized-Oberflächen und transparentes Tiefenwasser mit Schaum. Ohne die Assets laufen engine-eigene Fallbacks (Farbbänder).
3. Farben, Licht, Wolken und Post-Processing: *Project Settings → Game → Horizon Look*.
4. Props/Gebäude (Platzhalter aus Grundformen): `Tools/Content/generate_game_data.py` bearbeiten → ausführen → schreibt `Config/DefaultGame.ini`.
5. Charakter-Anpassung: `/Game/Horizon/Characters/DA_CustomizationCatalog` (Slots, Optionen, Paletten, Teile). Neu anlegen bzw. auf Prototyp-Werte zurücksetzen mit `Tools/Unreal/create_customization_catalog.py` oder im Asset per Button *Reset To Prototype Defaults*. Optionen nur **anhängen**, nie umsortieren/löschen – Profile speichern den Index. Fehlt das Asset oder ist es ungültig (*Validate Assets*), nutzt das Spiel die eingebauten Prototyp-Werte.
6. Basis-Charakter (Skeletal Mesh + Idle/Walk/Run), Editor geschlossen:
```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --factory-startup --python Tools/Blender/generate_character.py
& "<UE>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Horizon.uproject" -run=pythonscript -script="$PWD/Tools/Unreal/import_character.py"
```
   Schreibt `Art/Characters/SK_HorizonBody.fbx/.blend`, importiert nach `/Game/Horizon/Characters/Body/`, trägt Mesh/Animationen im Katalog (*Body*) ein und aktiviert Skeletal-Nutzung für `M_HorizonStylized`. Ohne Body-Asset fällt das Spiel auf den Grundformen-Körper zurück. Rig-Konventionen (Knochen auf den Proxy-Gelenken, Materialslots, Morphs *Slim/Sturdy*) stehen im Kopf des Blender-Skripts.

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

UE-Automation-Tests (`Source/Horizon/Tests`, Filter `Horizon`): Save-Roundtrip, Kompression, Backup-Recovery, Inventarregeln, Bauvalidierung auf generierter Insel.
- Editor: *Tools → Session Frontend → Automation* → „Horizon“ auswählen → Start.
- Headless (Editor muss geschlossen sein, sonst blockiert Live Coding den Build):
```powershell
& "<UE>\Engine\Build\BatchFiles\Build.bat" HorizonEditor Win64 Development -Project="$PWD\Horizon.uproject"
& "<UE>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Horizon.uproject" -ExecCmds="Automation RunTests Horizon; Quit" -unattended -nullrhi -nosplash
```

## Speicherorte
| Build | Pfad |
|---|---|
| Editor | `<Projekt>/Saved/SaveGames/Horizon/` |
| Paket (Windows) | `%LOCALAPPDATA%/Horizon/Saved/SaveGames/Horizon/` |

`Worlds/<WorldId>/world.hzs` (+ `.bak1–3`, `.v<N>.premigration`, `.corrupt`) · `Profiles/<ProfileId>.hzp`

## Paketieren
*Platforms → Windows → Package Project* (Shipping). `DirectoriesToAlwaysCook` und `MapsToCook` sind gesetzt, damit zur Laufzeit referenzierter Engine-Content mitgeliefert wird.
