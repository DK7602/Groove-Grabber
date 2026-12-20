# Grabber Audio Cloud: step 3 (Groove Grabber) progress

The plan is `docs/CLOUD-PLAN.md` in Song Savant (https://github.com/DK7602/Song-Savant), Part 1 and Part 2 "Groove
Grabber". Step 1 (the cloud and the shared `grabber_cloud` module) lives in https://github.com/DK7602/Grabber-Audio-Cloud;
step 2 (Song Savant 1.24.0) is the model. Each piece here is committed and pushed (branch claude/loving-knuth-7hdwu7) as
soon as it works, and ticked, so a session that stops (a usage limit, a container reset) carries on from the first
unticked item. Release: Groove Grabber 1.0.40 (version, Manual "Working away from home", CI green, the Windows link).

- [x] 1. The module in the build: a copy of `grabber_cloud` in `ThirdParty/grabber_cloud` (module 1.1.0: the drive rule
        with the drives read once, added in Grabber-Audio-Cloud for the library); `NEEDS_CURL` on the plug-in and GGTests,
        curl on Linux (CMake + build.yml); the tests use a made-up shared folder (`GRABBER_AUDIO_TEST_FOLDER`)
- [x] 2. "Only what you have": `ga::markInstalled` when the app or plug-in starts
- [x] 3. The drive rule: library folders, the library's sounds and saved kits' sounds kept by their drive; a drive
        that isn't plugged in keeps its sounds and marks ("not connected", never removed by a scan)
- [x] 4. `Source/core/CloudLink.*` (no UI): the home list up (`gg.library`: the measured sounds and the FX types, a
        gzipped file), away the generator picks from it; saved kits up and down (`gg.kit`, written into
        Documents/Groove Grabber/Kits, "picked away" flag); My Grooves (`gg.groove`, a backup before any change);
        clashes; the `device` item. Done: `gg::cloud::Link` (a SharedResourcePointer on the processor, started when the
        window opens), `homeLibraryOf` / `packLibrary` / `placeHere`, `plan` (the kits / grooves step), the coach's ON
        PURPOSE marks as the `gg.groove` "on-purpose" (newest wins); the processor's `soundsForKits` / `findSound` /
        `pickingFromHome`; kit backups in the app data's "Kit Backups"; `testCloud` covers the link offline (most of 7)
- [x] 5. Hearing a kit away: the real file when its drive is there, else a packed pad (TAKE ON TRIP, `gg.packed`),
        else a stand-in made to the sound's measurements ("sketch kit"). Done: `render::setSubstitute` (the link is
        it: `substituteFor`), `AudioCache::Heard`, `Source/core/StandIn.*` (a voice per kind, from the measurements;
        `testStandIns`: 35 of 38 heard as the same kind as the real one by sound alone, kicks and 808s on its note);
        TAKE ON TRIP is `Link::takeOnTrip` (FLAC up to 8 s per sound, `gg.packed`, packed again when the kit's sounds
        change), away `fetchPacked`; `Link::heardAs` / `standIns`; Kit Info says "Sketch" (`ExportOptions::standIns`)
- [x] 6. The CLOUD panel (header button): turn on (home / laptop), the code, I HAVE A CODE, status, SYNC NOW, clashes,
        TURN OFF HERE; MY KITS: TAKE ON TRIP and the "sketch kit" mark. Done: `Source/ui/CloudPanel.*` (Song Savant's
        words and buttons; the code hidden each time it opens), the header's cloud button (lit when on, amber while a
        clash waits), MY KITS' TAKE ON TRIP / ON THE TRIP (home) and the SKETCH / PACKED tags and "picked away from
        home" (laptop); screenshots cloud-off / -join / -home / -laptop and kits-cloud
- [x] 7. Tests (`testCloud`): home list -> away kits, a kit saved away opens at home, the drive rule, nothing offered for
        apps that aren't installed, offline then catching up, clashes keep both, grooves backed up. Done in `testCloud`
        (all offline: a list or change made with no internet waits in the outbox) and the screenshots' panel checks
- [ ] 8. Release 1.0.40: Manual "Working away from home", screenshots looked at, host test, CI green

## Notes for whoever carries on
- The module's source of truth is Grabber-Audio-Cloud `client/grabber_cloud` (change it there first, with its tests,
  then copy it here; `ThirdParty/grabber_cloud/README.md` says which commit this copy is).
- Song Savant reads saved kits from Documents/Groove Grabber/Kits, so a kit that comes down from the cloud is written
  there too.
- SAUCE edits stay with the song (the DAW project), so they don't travel; My Grooves do.
- A kit or groove file is kept and sent exactly as its text (hashed), never re-written on the way, or the two computers
  would keep sending it back and forth (a kit's paths differ on each computer: "where" finds them).
- The sync code is a password: never log it or put it in a file name.
