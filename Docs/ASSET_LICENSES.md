# Asset-Lizenzübersicht

Regel: Kein Asset ohne Eintrag in dieser Tabelle in `Content/`. Pflichtfelder vor dem Import prüfen.

| Asset / Paket | Quelle | Lizenz | Kommerziell | Weitergabe im Build | Änderungen | Attribution | Einschränkungen | Status |
|---|---|---|---|---|---|---|---|---|
| Engine BasicShapes (Cube, Sphere, Cylinder, Cone, Plane), BasicShapeMaterial | Unreal Engine | Unreal Engine EULA | ja | ja (nur in UE-Projekten) | ja | nein | nur mit Unreal Engine | Prototyp-Platzhalter |
| `/Engine/EngineSky` (Volumetric-Cloud-Material) | Unreal Engine | Unreal Engine EULA | ja | ja (nur in UE-Projekten) | ja | nein | nur mit Unreal Engine | in Verwendung |
| Insel-Meshes `Art/Export/*.fbx` (Palmen, Bäume, Felsen, Vegetation, Gebäude) | eigener Code (`Tools/Blender`) | Projekteigentum | ja | ja | ja | – | – | in Verwendung |
| `M_HorizonStylized`, `M_HorizonFoliage`, `M_HorizonWater` (per Skript erzeugt) | eigener Code (`Tools/Unreal`) | Projekteigentum | ja | ja | ja | – | – | in Verwendung |
| `/Engine/Maps/Entry` | Unreal Engine | Unreal Engine EULA | ja | ja | – | nein | – | Prototyp |
| Roboto (Standard-UI-Font der Engine) | Google / UE | Apache 2.0 | ja | ja | ja | Lizenztext beilegen | – | in Verwendung |
| Prozedurales Insel-Terrain, Charakter-Proxy | eigener Code | Projekteigentum | ja | ja | ja | – | – | Prototyp |

Stil-Referenzbilder des Auftraggebers sind **nur Moodboard** – sie werden nicht ins Projekt importiert, nicht nachgebaut und nicht als Texturquelle verwendet.

## Prüfschema für neue Assets
1. Quelle dokumentieren (URL, Kaufbeleg/Fab-Lizenzart „Standard“/„Personal“/„Professional“).
2. Lizenz: kommerzielle Nutzung, Weitergabe als Teil eines Spiels, Modifikation, Attribution, Sitzplatz-/Umsatzgrenzen.
3. CC-Lizenzen: nur CC0 oder CC-BY (Attribution in Credits). **Kein** CC-BY-NC, CC-BY-ND, CC-BY-SA ohne Rechtsprüfung.
4. KI-generierte Assets: Werkzeug-AGB prüfen, Herkunft dokumentieren (Steam verlangt Offenlegung bei KI-Inhalten).
5. Keine Inhalte aus bestehenden Spielen, Rips oder „Fan-Assets“.

## Eigene Assets – Pipeline (Blender → UE)
- Maßstab 1 Unit = 1 cm, Z-up, +X = vorne, Pivot am Boden.
- Modulares Raster 100 cm (Gebäude), Snap-Punkte als Sockets `SOCKET_*`.
- Saubere UV0 (Texturen) + UV1 (Lightmap, falls statisch), Texel-Dichte 512 px/m (Hero 1024).
- LOD0–LOD3 (~50 % Reduktion je Stufe), Collision `UCX_*` konvex, max. 8 Hüllen.
- Benennung: `SM_`, `SK_`, `M_`, `MI_`, `T_*_D/_N/_ORM`.
- Charaktere: ein gemeinsames Skelett, modulare Teile (Kopf, Haare, Oberteil, Hose, Schuhe, Accessoire) als eigene Skeletal Meshes, Morph Targets für Gesicht/Statur.
