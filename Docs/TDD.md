# HORIZON · Technical Design Document

Version 0.1 · Zielengine: Unreal Engine 5.8.4 (C++20) · Netzwerk: UE Replication, OnlineSubsystem (Null/Steam)

## 1. Analyse Ausgangslage

- Repository war leer. Keine bestehenden Systeme zu erhalten.
- Entwicklungscontainer: Linux, **keine Unreal-Engine-Installation**. Folge: engine-unabhängige Kernlogik (Persistenz-Container, Versionierung, Recovery) liegt im Modul `HorizonPersistence` als reines C++20 und wird per CMake/CTest außerhalb der Engine getestet. UE-Code wird mit Engine 5.8.4 unter Windows gebaut (`Docs/BUILD.md`).
- Prototyp verwendet ausschließlich Engine-Basis-Content (`/Engine/BasicShapes`, `/Engine/Maps/Entry`) und zur Laufzeit erzeugte Objekte (Input-Actions, Licht, Insel-Mesh). Kein binäres `.uasset` ist Voraussetzung für den Start. Alle Inhalte sind über Project Settings (`DefaultGame.ini`) datengetrieben austauschbar.

## 2. Architekturprinzipien

| Prinzip | Umsetzung |
|---|---|
| Server-Autorität | Jede zustandsändernde Aktion = Server-RPC + Server-Validierung. Singleplayer = Listen-Server ohne Clients (ein Codepfad). |
| Data-Driven | Items, Ressourcen, Gebäude in `UHorizonGameData` (DeveloperSettings) → später Primary Data Assets über denselben Lookup (`UHorizonGameData::Find*`). |
| Komponenten | Inventar, Interaktion, Bau, Aussehen sind `UActorComponent`s, wiederverwendbar für NPCs/Fahrzeuge. |
| Interfaces | `IHorizonInteractable`, `IHorizonSaveable` entkoppeln Systeme. |
| Gameplay Tags | IDs für Items/Gebäude/Ressourcen (`Item.*`, `Build.*`, `Node.*`). |
| Kein Tick als Default | Komponenten ticken nur, wenn nötig (Bauvorschau, Fokus-Trace mit 15 Hz). |
| Persistenz entkoppelt | Systeme kennen nur `IHorizonSaveable` + `UPROPERTY(SaveGame)`. Dateiformat/Recovery kennt kein Gameplay. |

## 3. Projektstruktur

```
Horizon/
├─ Horizon.uproject
├─ Config/                 DefaultEngine/Game/Input/GameplayTags.ini
├─ Source/
│  ├─ Horizon.Target.cs, HorizonEditor.Target.cs
│  ├─ HorizonPersistence/  Engine-unabhängig: Container, Atomic Write, Backups, Versionierung
│  └─ Horizon/
│     ├─ Core/             GameInstance, GameMode, GameState, Settings, GameData, VisualSettings (Look), Viewport
│     ├─ Character/        Charakter, Bewegung, Aussehen, Kamera
│     ├─ Player/           PlayerController, PlayerState
│     ├─ Interaction/      IHorizonInteractable
│     ├─ Inventory/        Items, InventoryComponent (FastArray)
│     ├─ World/            Insel-Generator, Umgebung, Ressourcenknoten, Material-Bibliothek
│     ├─ Building/         Buildable, BuildComponent
│     ├─ SaveSystem/       SaveGame-Klassen, SaveSubsystem, WorldState-Registry, Migrationen
│     ├─ Multiplayer/      SessionSubsystem
│     ├─ Menu/             Menü-GameMode, Charakter-Vorschaubühne
│     └─ UI/               Slate-Designsystem + Screens, UI-Subsystem
├─ Tests/Persistence/      CTest-Suite für HorizonPersistence
├─ Tools/Content/          Daten-Generator für Props/Gebäude (→ DefaultGame.ini)
├─ Tools/Unreal/           Editor-Python: Master-Materialien
├─ Content/                (folgt: Characters, Environment, Buildings, Resources, Vehicles, Space, UI, Audio, VFX)
└─ Docs/
```

Spätere Module (eigene UE-Module, sobald Umfang es rechtfertigt): `HorizonEconomy`, `HorizonNPC`, `HorizonSpace`, `HorizonUI` – jeweils mit Abhängigkeit nur auf `Horizon` Core-Interfaces.

## 4. Savegame-System

### 4.1 Datenmodell

| Datei | Besitzer | Inhalt |
|---|---|---|
| `Profiles/<ProfileId>.hzp` | jeder Spieler lokal | Charakterdesign, Name, Geschlecht, Stimme, freigeschaltete Kosmetik, persönliche Fortschritte/Quests, Statistiken |
| `Worlds/<WorldId>/world.hzs` | Host/Server | Weltmeta, Seed, Gebäude, Ressourcenknoten-Zustände, zerstörte Objekte, Wirtschaft, Technologien, Missionen, Schiffe/Stationen/Planeten (sobald implementiert), **Spielerdatensätze** (Position, Rotation, Inventar, Ausrüstung) je PersistentPlayerId |

**ADR-01 – Inventar ist weltgebunden.** Inventar/Ausrüstung liegen im Welt-Save beim Host, nicht im Profil. Gründe: Items stammen aus der Weltwirtschaft (keine Duplikation zwischen Welten), Server-Autorität, Rejoin funktioniert auch bei Client-Datenverlust. Das Profil enthält welt-übergreifende Daten (Aussehen, Kosmetik, persönliche Erfolge). Optionaler „Reisecharakter“-Modus später möglich, ohne Formatbruch.

### 4.2 Dateiformat (HorizonPersistence)

```
Header (64 Byte, little-endian)
  magic "HZSV" | containerVersion u16 | flags u16 | kind u32 (WRLD/PROF)
  schemaVersion u32 | sequence u64 | savedUnixUtc i64
  metaSize u32 | payloadSize u32 | rawPayloadSize u32 | bodyCrc32 u32
  reserved[12] | headerCrc32 u32
Meta   key/value (UTF-8, längenpräfixiert) – Weltname, Spielzeit, Charaktername … für Slot-Listen ohne Payload-Load
Payload  UE-SaveGame-Bytes (tagged properties), optional Oodle-komprimiert (flags bit0)
```

- **Tagged Property Serialization** (`UGameplayStatics::SaveGameToMemory`) toleriert hinzugefügte/entfernte Felder → die meisten Updates benötigen keine Migration.
- `schemaVersion` steuert semantische Migrationen (Umbenennungen, Umrechnungen).

### 4.3 Schreibvorgang (atomar)

1. Payload serialisieren, optional komprimieren, CRC berechnen.
2. Schreiben nach `<file>.tmp`, `fflush` + `fsync`/`_commit`.
3. Rotation `bak2→bak3`, `bak1→bak2`, **Kopie** `<file>→bak1` (Original bleibt bis zum Tausch bestehen).
4. `rename(tmp, file)` (atomarer Austausch auf NTFS/ext4).
5. Fehler in 1–4 → Original unverändert, Fehler wird gemeldet.

`sequence` ist monoton. Beim Laden werden `file` und `tmp` validiert; die gültige Datei mit höchster Sequenz gewinnt (Absturz zwischen 2 und 4 verliert nichts). Danach Fallback `bak1…bak3`. Recovery wird dem Spieler angezeigt.

### 4.4 Versionierung & Migration

`Evaluate(fileVersion, current, minSupported)` → `UpToDate | Migratable | TooOld | TooNew`.
- `Migratable`: vor dem ersten Überschreiben wird `<file>.v<N>.premigration` angelegt; danach Migrationsschritte `N→N+1` (`HorizonSaveMigrations.cpp`) in Reihenfolge.
- `TooNew`/`TooOld`: Welt wird nicht geladen und **nie** überschrieben; UI zeigt Grund.

### 4.5 Erfassung des Weltzustands

`UHorizonWorldStateSubsystem` (UWorldSubsystem, nur Server) führt eine Registry aller `IHorizonSaveable`-Actors (Registrierung in `BeginPlay`).
- **Runtime-gespawnt** (Gebäude): Record = GUID + Klasse + Transform + SaveGame-Bytes → beim Laden `SpawnActorDeferred`, Bytes einspielen, `FinishSpawning`.
- **Generiert/platziert** (Ressourcenknoten): stabile GUID aus Seed+Index; Record = GUID + SaveGame-Bytes; zerstörte IDs separat.
- Serialisierung generisch: `FObjectAndNameAsStringProxyArchive` mit `ArIsSaveGame` → nur `UPROPERTY(SaveGame)`.

### 4.6 Auslöser

Manuell (Pause-Menü), Autosave (konfigurierbar 0/5/10/15 min, nur Server), Spieler verlässt Welt (Datensatz + gedrosseltes Speichern), Rückkehr ins Menü, Fenster schließen (`UHorizonGameViewportClient::CloseRequested`), Fallback `GameMode::EndPlay`.

### 4.7 Steam Cloud

Speicherpfad `Saved/SaveGames/Horizon/` (Windows: `%LOCALAPPDATA%/Horizon/Saved/SaveGames/Horizon`). Steam Auto-Cloud: Root `WinAppDataLocal`, Unterpfad `Horizon/Saved/SaveGames/Horizon`, Muster `*.hzs;*.hzp`, `.tmp`/`.bak*` ausgeschlossen. Ab Stufe 2 wird der Welt-Save in Regionsdateien (`island_<id>.hzs`, `planet_<id>.hzs`) geteilt; nur geänderte Regionen werden geschrieben (kleine, seltene Uploads).

## 5. Multiplayer-Architektur

- Modell: Listen-Server (Host) mit bis zu 3 Clients. Code ist Dedicated-Server-fähig (keine Annahme „Server hat lokalen Spieler“; Weltaufbau in `GameMode`, Darstellung in `GameState`-RepNotify).
- Transport: OSS **Null** (LAN/Direkt-IP, Entwicklung), OSS **Steam** + SteamSockets (Release). Umschaltung in `DefaultEngine.ini`.
- **Identität**: `PersistentPlayerId` = Plattform-ID (Steam) falls verfügbar, sonst Profil-GUID per Login-Option `?HorizonId=`. Wird in `GameMode::InitNewPlayer` vor dem Spawn gesetzt → Spawn direkt an gespeicherter Position.
- Aussehen: Client sendet `FHorizonAppearance` per Server-RPC → `PlayerState` (repliziert, RepNotify) → Pawn wendet an. Alle Clients sehen individuelle Designs.
- Replikation:
  - Inventar: `FFastArraySerializer`, `COND_OwnerOnly`.
  - Ressourcenknoten: Dormancy `DORM_DormantAll`, Flush bei Änderung.
  - Gebäude: repliziert, Dormancy nach Spawn.
  - Insel-Terrain/Umgebung: **nicht repliziert**, deterministisch aus repliziertem Seed auf jeder Maschine erzeugt.
- **Reconnect**: Server speichert Datensatz bei `Logout`; Client merkt sich letzte Adresse; bei Netzwerkfehler → Menü mit „Erneut verbinden“. Rejoin mit gleicher ID stellt Position + Inventar wieder her.
- **Host schließt Welt**: Speichern → Session zerstören → Clients erhalten Meldung → Menü. Erneutes Hosten lädt dieselbe Welt, Spieler setzen fort.
- **Host-Migration (später)**: Welt-Save ist vollständig serverseitig serialisierbar; periodische Snapshot-Spiegelung an einen Client ermöglicht Fortsetzung durch neuen Host.

## 6. Charakter-Editor

- `FHorizonAppearance` (USTRUCT, repliziert, gespeichert): Name, Gender (nur Identität), Stimme (Typ, Tonhöhe), Größe, Statur, Gesichtsform/Augen/Nase/Mund (Indizes), Hautton/Haar-/Augenfarbe (`FLinearColor`), Frisur, Oberteil, Schuhe, Accessoire (Indizes + Farben).
- Keine Kopplung: Gender beeinflusst weder Körper, Stimme, Kleidung noch Gameplay.
- `UHorizonAppearanceComponent` baut den Körper modular aus Teilen und setzt Materialparameter. Prototyp (implementiert): Teile aus `UHorizonCustomizationCatalog` (`DA_CustomizationCatalog`) als Grundformen je Gelenk, Farbquelle je Teil, Statur-Skalierung, Spiegelung; Katalog wird beim ersten Zugriff synchron geladen (klein, Engine-Shapes). Skeletal-Körper (implementiert): `SK_HorizonBody` aus `Tools/Blender/generate_character.py`, Knochen exakt auf den Proxy-Gelenken; Optionsteile hängen per Bone-Attachment am Skelett (Default je Gelenk, überschreibbar per `Bone`), Statur über Morphs *Slim/Sturdy* + Schulter-/Hüftabstand im Anim-Thread. Animation ohne Anim Blueprint: `UHorizonLocomotionAnimInstance` (eigener `FAnimInstanceProxy`) blendet Idle ↔ Walk ↔ Run nach Bodengeschwindigkeit mit gemeinsamer Gangphase. Produktion: `USkeletalMeshComponent`-Slots (Leader-Pose / Skeletal Mesh Merge) mit Morph Targets für Gesicht/Statur, Teile über `UHorizonCustomizationCatalog` (Primary Data Asset, Soft-Refs, asynchron geladen). Die Datenstruktur bleibt identisch, Saves bleiben kompatibel.
- Validierung: Server klemmt Werte (Größe 0.9–1.1, Indizes in Katalogbereich, Namenslänge).

## 6a. Produktionskette (implementiert)

- **Daten** (`Tools/Content/generate_game_data.py` → `DefaultGame.ini`): `Recipes` (Inputs, Outputs, Sekunden), Stationen am Gebäude (`Recipes` = Handwerk, `ProductionRecipe` = automatischer Zyklus, `bSettlementStorage` = Lagerzugang), Werkzeugbonus an Ressourcenknoten (`ToolItem`, `ToolBonusYield`).
- **Siedlungslager**: `UHorizonSharedInventoryComponent` auf `AHorizonGameState` – gleiche Regeln wie das persönliche Inventar, aber an alle repliziert; gespeichert in `UHorizonWorldSave::SettlementStorage` (additiv, kein Schema-Bump).
- **Ausgeben**: `HorizonCrafting::Consume` nimmt erst aus dem Inventar, Rest aus dem Lager, alles-oder-nichts. Bauen und Handwerk nutzen dieselbe Regel (Client-Vorschau = Server-Prüfung).
- **Handwerk**: `UHorizonCraftingComponent` (Charakter) – Server-RPCs für Herstellen, Ein-/Auslagern, Produktion an/aus; Server prüft Station, Reichweite (650 cm), Material und Platz für das Ergebnis.
- **Produktion**: `AHorizonBuildable::TickProduction` (Server-Timer 0,5 s): Inputs werden beim Zyklusstart aus dem Lager genommen, Output am Ende eingelagert; volles Lager → Output wartet (`StorageFull`). `CycleRemaining`, `bOutputPending`, `bProductionEnabled` sind SaveGame-Felder → Zyklen überleben Speichern/Laden. Clients erhalten Zustand + Endzeitpunkt (Server-Weltzeit) und berechnen den Fortschritt selbst – kein Replikationsverkehr pro Tick.
- **UI**: Interaktion mit einer Station öffnet lokal den Stationsbildschirm (`IHorizonInteractable::InteractLocally`, kein RPC).

## 7. NPC-Skalierung (Planung)

| Stufe | Bedingung | Simulation |
|---|---|---|
| Voll | < 40 m, sichtbar | StateTree-KI, Animation, Navigation |
| Vereinfacht | Insel geladen | Mass Entity Agenten, Zeitslices (4 Hz) |
| Statistisch | Insel/Planet entfernt | Bilanzrechnung pro Minute, keine Actors |

## 8. Performance-Budgets

| Bereich | Budget (Medium, 1080p, GTX 1060) |
|---|---|
| Frame | 16.6 ms (Game 6 ms, Render 8 ms) |
| Ticking Actors | < 150 aktiv |
| Netzwerk | < 30 KB/s pro Client im Normalbetrieb |
| Welt-Save | < 2 MB komprimiert in Stufe 1–2 |
| Ladezeit | < 15 s SSD |

Lumen/Nanite: Lumen optional ab „High“, Nanite nur für Felsen/Ruinen-Hero-Meshes; Low/Medium nutzen Distance-Field-AO-freie Pfade + vorberechnete Skylight-Erfassung.

## 9. Teststrategie

- `Tests/Persistence`: CTest (Container, CRC, Korruption, Recovery, Sequenzwahl, Versionierung, Pre-Migration-Backup).
- UE Automation Tests (`Horizon.*`) für Inventar, Bauvalidierung, Save-Roundtrip (folgt mit Engine-Build).
- Multiplayer-Testmatrix: PIE 3 Clients, Disconnect-Simulation (`net.PktLoss`, Prozess-Kill), Host-Neustart.
