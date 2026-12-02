# HORIZON · Art Direction

Verbindlicher Stilrahmen für alle Assets, Shader, Licht und UI. Die Referenzbilder des Auftraggebers dienen nur als **Stimmungs- und Qualitätsreferenz**. Konkrete Figuren, Bauwerke, Silhouetten, Texturen oder Kompositionen werden daraus nicht übernommen (z. B. keine Kopie der großen Steinkopf-Statue aus Referenz 1).

## 1. Stil in einem Satz
**Sonnige, saubere Stylized-PBR-Welt:** große, weiche Formen, gesättigte Farben, klares Licht, Wasser als Hauptdarsteller – vom tropischen Archipel bis zu leuchtenden Alien-Biomen und klobiger Block-Raumfahrttechnik.

## 2. Formensprache

| Ebene | Regel | Referenz |
|---|---|---|
| Natur | Low-to-mid-poly, sichtbare Facetten an Fels/Klippe, weiche Rundungen an Vegetation | Ref. 2, 3 |
| Felsen | Facettiert, grau-braun, Moos/Gras-Kappen oben, gestufte Klippenterrassen | Ref. 2, 3 |
| Palmen | Gebogener, segmentierter Stamm, 5–7 breite, gezackte Wedel, leicht übertrieben | Ref. 2, 3 |
| Gebäude (Insel) | Holz + Strohdach, dicke Kanten, leicht schief, große Dachüberstände | Ref. 2, 3 |
| Charaktere | Stilisiert, schlanke Gliedmaßen, große Hände/Füße, klare Silhouette, erdige Kleidung mit Akzentfarbe | Ref. 1 |
| Alien-Planeten | Organische Riesenpflanzen, Komplementärkontrast Orange ↔ Blau, Biolumineszenz | Ref. 4 |
| Raumfahrt-Tech | Modulare **Block-Ästhetik** (50-cm-Raster, gefaste Kanten), Industrie-Gelb/Grau, Cyan-Hologramme | Ref. 5 |

Silhouettenregel: Jedes interaktive Objekt muss als **Schwarz-Silhouette** erkennbar sein.

## 3. Farbpaletten (sRGB)

**Archipel (Stufe 1–2)**

| Rolle | Hex |
|---|---|
| Tiefsee | `#1E6FB8` |
| Mittleres Wasser | `#1FA3D3` |
| Lagune / Flachwasser | `#3FD0D6` |
| Brandungsschaum | `#F3FBF9` |
| Sand | `#EED9A6` |
| Gras hell / dunkel | `#7CC243` / `#3F9A3A` |
| Fels / Klippe | `#6F6A66` / `#8A8580` |
| Holz hell / dunkel | `#B07A45` / `#7A4E2A` |
| Strohdach | `#E2B45A` |
| Himmel Zenit / Horizont | `#7FC1F0` / `#D4ECFA` |

**Alien-Planeten (Stufe 4):** Koralle `#F25C54`, Glut-Orange `#FF7A2F`, Pilzrosa `#F2A0A0`, Leuchtblau `#3B6FE0`, Eis-Teal `#2AA6B8`, Nachthimmel `#0E3A55`.

**Raumfahrt (Stufe 3/5):** Industrie-Gelb `#F2B33D`, Stahl `#4A5560` / `#2D343C`, Panel-Weiß `#E8EDF2`, Hologramm-Cyan `#39D3F2`, Warnrot `#E5484D`.

Regeln: maximal 3 Hauptfarben pro Bildausschnitt + 1 Akzent. Schatten werden nicht grau, sondern kühl-blau (Skylight). Kein reines Schwarz und kein reines Weiß außer bei Schaum und Highlights.

## 4. Licht & Atmosphäre
- Sonne hoch (45–60°), warm (`#FFF2DC`), harte, aber nicht schwarze Schatten.
- Skylight kräftig (Ambient ≈ 35 % der Sonne), blau getönt.
- Volumetrische Wolken: wenige große Cumulus-Ballen, hohe Basis.
- Höhennebel minimal, nur für Tiefenstaffelung (Horizont aufhellen).
- Post: Sättigung +10–15 %, Kontrast +5 %, sanftes Bloom, leichte Vignette, kein Motion Blur, kein Filmkorn.
- Tag/Nacht (später): goldene Stunde und Mondnacht mit Biolumineszenz als Highlight-Zeiten.

## 5. Materialien
- **Master-Material `M_HorizonStylized`**: Grundfarbe + leichte Farbvariation, hohe Rauheit (0,75–0,9), geringer Specular-Anteil, schwacher Fresnel-Randschimmer. Alle Props nutzen Material-Instanzen davon.
- **Texturen**: handgemalt anmutende Gradienten statt fotografischer Details; 512 px/m, gezielte Kantenhighlights (Bevel im Mesh oder Curvature-Map).
- **Wasser `M_HorizonWater`**: Farbverlauf nach Tiefe (Lagune → Tiefsee), weißer Schaum an Uferkanten und Felsen, leichte Wellen-Normals, klare Sonnenreflexe. Das ist das wichtigste Material des Spiels.
- **Vegetation**: Two-sided Foliage, Subsurface-Anteil für durchleuchtete Blätter, sanfter Wind (WPO).

## 6. Technische Umsetzung (UE 5.8.4)

| Thema | Entscheidung |
|---|---|
| Rendering | Lumen GI ab „Hoch“, darunter Skylight + Distance-Field-AO aus; Virtual Shadow Maps ab „Hoch“, sonst Cascaded Shadows |
| Nanite | nur Klippen/Felsen-Hero-Meshes; Vegetation und Props klassisch mit LODs |
| Wolken | Volumetric Clouds ab „Mittel“, darunter Sky-Dome-Textur |
| Wasser | eigenes Mesh mit Tiefen-Material (kein Water-Plugin: zu teuer für Low-End, schwer replizierbar) |
| Datengetrieben | Alle Look-Werte in **Project Settings → Horizon Look** (`UHorizonVisualSettings`); Inselfarben, Wasserfarben, Licht, Post-Processing ohne Code änderbar |

## 7. Asset-Pipeline
`Tools/Blender/build_assets.py` baut alle Insel-Assets prozedural: facettierte Low-Poly-Formen, gefaste Holzkanten, Vertexfarben als Licht-/AO-Verlauf (RGB) und Windgewicht (Alpha), benannte Material-Slots, die zur Laufzeit aus dieser Palette (`Tools/Blender/horizon_assets/palette.py`) eingefärbt werden, sowie UCX-Kollision. Neue Assets folgen demselben Muster: eine Funktion im passenden Modul und ein Eintrag in `ASSETS`.

Stilregeln aus Referenz 1, die die Generatoren umsetzen: breite, gelappte Palmblätter mit Mittelfalte (keine dünnen Wedel); Felsen als konvexe Hüllen mit wenigen großen Facetten, warm-graubraun, Grasbüschel oben; Farne statt runder Büsche; Hütten aus senkrechten Brettern mit gestuftem Strohdach, X-Streben, Veranda und Requisiten; Felsen im Flachwasser; heller Lagunengürtel und schmaler Schaumrand. `Tools/Blender/render_lookdev.py` rendert die Referenzszene zur Abnahme.

## 8. Prototyp-Stand
Der Prototyp nutzt bereits Palette, Licht, Wolken, Post-Processing, Tiefen-Farbverlauf des Wassers mit Schaumring, facettierte Felsklippen und zusammengesetzte Primitive als Platzhalter-Props. `Tools/Unreal/create_horizon_materials.py` erzeugt im Editor die beiden Master-Materialien. Sobald sie vorhanden sind, verwendet das Spiel sie automatisch (transparentes Tiefenwasser statt Farbbändern). Finale Meshes folgen über die Blender-Pipeline (`Docs/ASSET_LICENSES.md`).
