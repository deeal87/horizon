# Steam-Release-Checkliste

Release-Regel: **kein Build mit bekanntem Blocker (Datenverlust, Crash, Softlock, Rechtsthema).**

## Steamworks & Store
- [ ] Steamworks-Partnerkonto, App Fee bezahlt, eigene AppId (ersetzt 480 in `DefaultEngine.ini`)
- [ ] Store-Seite: Capsules (Header 920×430, Small 462×174, Main 1232×706, Vertical 748×896, Library 600×900/3840×1240/Logo), 5+ Screenshots, Trailer
- [ ] Inhaltsumfrage inkl. Offenlegung KI-generierter Inhalte
- [ ] Altersfreigaben (IARC über Steam), Datenschutzhinweis
- [ ] Coming-Soon-Seite ≥ 2 Wochen vor Release, Review-Prozess eingeplant (bis zu 5 Werktage)

## Technik
- [ ] OSS Steam + SteamSockets aktiv, Overlay (Shift+Tab) funktioniert, Einladungen → Join getestet
- [ ] Steam Input: Controller-Konfiguration (Xbox/PS/Steam Deck), Glyphen nach Eingabegerät
- [ ] Achievements & Stats im Partner-Portal angelegt, IDs im Code gemappt, offline-tolerant
- [ ] Steam Cloud (Auto-Cloud): Root `WinAppDataLocal`, Pfad `Horizon/Saved/SaveGames/Horizon`, Muster `*.hzs;*.hzp`, Quota ≥ 200 MB / 500 Dateien; `.tmp`/`.bak*` ausgeschlossen; Konfliktfall getestet (zwei PCs)
- [ ] Depot: nur Shipping-Build, keine PDBs/Debug-Dateien, Redistributables (VC++ / DirectX) über Steam-Installskript
- [ ] Erststart ohne Internet, ohne Steam (Fehlermeldung statt Crash)
- [ ] Steam Deck: Kompatibilitätsprüfung (Textgröße, Controller-only, 30 FPS Low)

## Qualität
- [ ] Savegame-Matrix: Neu/Laden/Autosave/Alt+F4/Absturz/Strom aus (VM-Snapshot)/voller Datenträger/schreibgeschützt
- [ ] Migration: Saves der letzten Public-Version laden, Original bleibt erhalten
- [ ] Multiplayer: 4 Spieler 2 h Soak, Disconnect/Reconnect ×50, Host-Neustart, Latenz 150 ms + 2 % Paketverlust
- [ ] Performance-Ziele (TDD §8) auf Min-Spec und Rec-Spec, Shader-Precompile beim Start (PSO-Cache)
- [ ] Crash-Reporter aktiviert, Symbole archiviert
- [ ] Lokalisierung DE/EN vollständig, keine Hardcoded-Strings außerhalb `LOCTEXT`
- [ ] Barrierefreiheit: Textskalierung, Farbenblind-Modi, Untertitel, Tastenbelegung frei

## Recht
- [ ] Asset-Lizenzübersicht vollständig (`Docs/ASSET_LICENSES.md`), Credits-Screen mit Attributionen
- [ ] Unreal Engine: Royalty-Meldung ab 1 Mio. USD Bruttoumsatz, „Powered by Unreal“ gemäß EULA
- [ ] Markenrecherche „HORIZON – Islands of Tomorrow“ (Namenskonflikte prüfen, ggf. Untertitel als Hauptmarke)
- [ ] EULA / Datenschutzerklärung (Multiplayer-IPs, Telemetrie falls vorhanden)
