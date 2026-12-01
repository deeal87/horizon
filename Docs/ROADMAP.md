# HORIZON · Vertical Slice Plan & priorisierte Aufgaben

## Prototyp 0 (dieses Repository) – Akzeptanzkriterien

| # | Funktion | Umsetzung | Status |
|---|---|---|---|
| P0-01 | Charakter erstellen | `SHorizonCharacterCreator` + `UHorizonAppearanceComponent` + Vorschaubühne | implementiert |
| P0-02 | Geschlecht wählen | `EHorizonGender`, rein identitätsbezogen | implementiert |
| P0-03 | Charakter speichern | `UHorizonProfileSave` → `.hzp` | implementiert |
| P0-04 | Welt erstellen | Menü → `CreateWorld` → `world.hzs` + Travel | implementiert |
| P0-05 | Welt speichern | manuell, Autosave, Verlassen, Fenster schließen | implementiert |
| P0-06 | Welt laden | Weltbrowser, Recovery, Versionsprüfung | implementiert |
| P0-07 | Position wiederherstellen | Spielerdatensatz je PersistentPlayerId | implementiert |
| P0-08 | Ressourcen sammeln | `AHorizonResourceNode` + Interaktion + Inventar | implementiert |
| P0-09 | Gebäude platzieren | `UHorizonBuildComponent` (Raster/Frei, Rotation, Vorschau, Kollision, Kosten, Verschieben, Entfernen) | implementiert |
| P0-10 | MP-Welt erstellen | Hosten (Listen-Server, OSS-Session) | implementiert |
| P0-11 | MP-Welt speichern | Server speichert alle Spieler + Welt | implementiert |
| P0-12 | MP-Welt erneut laden | Weltbrowser → Hosten | implementiert |
| P0-13 | Spieler erneut verbinden | Logout-Datensatz + „Erneut verbinden“ | implementiert |

Verifikation: `HorizonPersistence` automatisiert getestet (CTest). UE-Teile: manueller Testplan unten, sobald mit UE 5.8.4 gebaut.

### Manueller Testplan P0
1. Start → Charakter anlegen (Name, Geschlecht „divers“, Farben) → Speichern → Neustart → Charakter unverändert.
2. Neue Welt „Test“ → 5 Holz, 5 Stein sammeln → Hütte bauen → 20 m laufen → Pause → Speichern → Hauptmenü → Laden → Position, Inventar, Hütte identisch.
3. Alt+F4 im Spiel → Neustart → „Weiterspielen“ → Zustand identisch.
4. `world.hzs` mit Hex-Editor beschädigen → Laden → Hinweis „aus Backup wiederhergestellt“.
5. Host + 2 Clients (PIE „Play as Listen Server“, 3 Spieler, *Run under one process* aus) → jeder baut → Client beendet Prozess → rejoin → Position/Inventar korrekt.
6. Host speichert & schließt → Clients im Menü mit Meldung → Host lädt Welt erneut → Clients rejoin → alles erhalten.

## Vertical Slice (Phase 2) – „Eine Insel, die Spaß macht“

Ziel: 45 Minuten Spielzeit, eine vollständige Kette Holz → Bretter → Werkstatt → Werkzeug-Upgrade, ein Bewohner, Tag/Nacht.

## Priorisierte Aufgabenliste

**P0 = Blocker · P1 = Vertical Slice · P2 = Phase 3+**

| Prio | Aufgabe | Phase | Aufwand |
|---|---|---|---|
| P0 | ✅ UE-Build unter Windows verifizieren, Compile-Fixes (UE 5.8.4, 2026-11-30) | 1 | S |
| P0 | ✅ Automation Tests: Save-Roundtrip, Inventar, Bauvalidierung (`Horizon.*`, 2026-11-30) | 1 | M |
| P0 | ✅ Skeletal-Mesh-Basischarakter (eigenes Rig, Blender) + Locomotion-Anims (2026-12-01; prozedural generiert, Programmer-Art – finale Modellierung offen) | 1 | L |
| P0 | Editor-Skript `create_horizon_materials.py` in UE 5.8.4 ausführen, Wasser/Look gegen Art Direction abnehmen | 1 | S |
| P1 | Blender-Generator für Low-Poly-Props (Palmen, Felsen, Hütten) → ein Mesh pro Prop + LODs, ersetzt Primitive-Komposition | 2 | L |
| P1 | Instanced Rendering (HISM) für Ressourcenknoten, sobald Props Einzel-Meshes sind | 2 | M |
| P1 | Wasser: Wellen-Normals, Uferschaum-Animation, Unterwasser-Postprocess | 2 | M |
| P2 | Alien-Biom-Kit (Ref. Planeten) und Block-Tech-Kit für Stationen (Ref. Raumfahrt) | 5 | XL |
| P0 | ✅ `UHorizonCustomizationCatalog` (Primary Data Asset) statt Primitive-Proxy (2026-11-30; Teile noch Grundformen bis Skeletal-Mesh-Charakter) | 1 | M |
| P1 | ✅ Crafting-Komponente + Rezepte (datengetrieben) (2026-12-01) | 2 | M |
| P1 | ✅ Produktionsgebäude mit Zyklus (Sägewerk: Holz → Bretter) (2026-12-01) | 2 | M |
| P1 | ✅ Gemeinsames Siedlungslager (GameState-Inventar) (2026-12-01) | 2 | S |
| P1 | Erster Bewohner (StateTree: wohnen, arbeiten, essen) | 2 | L |
| P1 | Tag/Nacht-Zyklus (Sonnenrotation, gespeichert) | 2 | S |
| P1 | Klettern, Tauchen, Gleiten | 2 | L |
| P1 | Gebäude-Upgrades + Deko-Farbslots | 2 | M |
| P1 | Stilisiertes Wasser-Material + Vegetation (eigene Assets) | 2 | L |
| P1 | Audio-Grundgerüst (MetaSounds, Mixer, Lautstärkeregler) | 2 | M |
| P1 | Steam OSS aktivieren, Einladungen über Overlay | 3 | M |
| P1 | Client-seitiges Netzwerk-Profiling, Relevanz/Dormancy-Tuning | 3 | M |
| P2 | Regionsbasierte Saves (Archipel) | 4 | M |
| P2 | Schiffbau + Navigation + Handelsrouten | 4 | XL |
| P2 | Mass-Entity-NPC-Simulation | 4 | XL |
| P2 | Raumfahrt (Module, Orbit, Station) | 5 | XL |
| P2 | Achievements, Stats, Cloud, Steam Input | 6 | M |
