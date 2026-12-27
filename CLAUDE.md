# Groove Grabber: notes for Claude

Groove Grabber is a JUCE 8 plug-in and standalone app (VST3, AU, Standalone; LV2 on Linux). It builds four drum kits from the user's own sample library to fit a typed song description, and exports them for the DAW's drum sampler (Groove Agent, Drum Rack, FPC, Drum Machine Designer, Impact...). The SAUCE page teaches how the drums go in each genre, style and decade. The owner may sell it later, so keep it DAW-neutral: anything Cubase-only belongs in the Cubase guide in `Daws.cpp`. The owner uses **Cubase on Windows**. They install builds from the GitHub Actions artifacts (Groove-Grabber-Windows). They make rap, rock, country and pop, and don't use profanity, so keep kit names, examples and UI text clean.

## Build and test (Linux container)

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release        # JUCE 8.0.10 comes in via FetchContent
cmake --build build --target GGTests -j8              # the test runner
cmake --build build --target GrooveGrabber_VST3 -j8   # the plug-in
./build/GGTests_artefacts/Release/GGTests             # engine tests (all must pass)
xvfb-run -a -s "-screen 0 1920x1200x24" ./build/GGTests_artefacts/Release/GGTests --shots /tmp/shots   # + UI screenshots
xvfb-run -a ./build/GGTests_artefacts/Release/GGTests --host "build/GrooveGrabber_artefacts/Release/VST3/Groove Grabber.vst3"
./build/GGTests_artefacts/Release/GGTests --classify <folder>   # TSV of what the analyser measures and decides per file
```

- A fresh container without the Linux dev packages (CI's list in `.github/workflows/build.yml`) and no apt mirror: configure with `-DGG_LINUX_MINIMAL=ON` and `CXXFLAGS="-DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 -DJUCE_ALSA=0 -DJUCE_JACK=0"` (the flags reach JUCE's juceaide too). The tests, screenshots and `--host` don't need ALSA or those X extensions.
- `--host` loads the VST3 the way a DAW does: scan, play, save and restore state, open the window, close. It runs three rounds. Windows CI runs it too. A crash there is what kept the plug-in out of Cubase until 1.0.6.
- Don't download and run pluginval or other outside executables: the environment blocks it. Use `--host` instead.
- Look at the screenshots: Read `/tmp/shots/*.png` after UI changes.

## Releasing a version

1. Bump `VERSION` in `CMakeLists.txt` (`project(GrooveGrabber VERSION x.y.z ...)`). The app, the About page and the manual's `{VERSION}` all read it.
2. Update `Resources/Manual.md`, the in-app manual (F1 / the ? button), whenever behaviour changes.
3. Commit with the session's attribution trailer and push to `main`. CI (`.github/workflows/build.yml`) builds macOS, Windows and Linux, and runs the tests and the Windows host test.
4. `gh run watch <id> -R DK7602/Groove-Grabber --exit-status`. Artifact and log downloads are blocked by the proxy. Read the Windows host-test result from the job's annotations: `gh api repos/DK7602/Groove-Grabber/check-runs/<job id>/annotations`.
5. Give the user the run URL (artifact "Groove-Grabber-Windows").

## The Grabber Audio Cloud (working away from home)

Groove Grabber's part of the cloud (step 3 of `docs/CLOUD-PLAN.md` in Song Savant) is tracked in
`docs/CLOUD-PROGRESS.md`: carry on from the first unticked item, committing and pushing after each piece. The shared
code is a copy of Grabber-Audio-Cloud's `client/grabber_cloud` in `ThirdParty/grabber_cloud` (change it there first).
- The drive rule (`Source/core/Drives.*`): a sound or folder on another drive is also kept by that drive ("vol|<id>|SanDisk
  Extreme|Samples/..."), so another letter finds it. `drives::now()` reads the drives at most every 3 s (a library is
  thousands of sounds); `portable` / `place` / `fileFor`. Library folders keep "where" in the settings (`SourceFolder::
  connected`, `drive`); the library cache (version 5) keeps paths by drive and sets aside (`parked`, never removes) the
  sounds of a drive that isn't plugged in; a kit's `SlotState` keeps "where" beside "path" (`fromVar` finds it, or keeps
  the portable form while the drive is away); `AudioCache::get` reads a portable path wherever its drive is today.
- The link (`Source/core/CloudLink.*`, `gg::cloud::Link`, a SharedResourcePointer the processor listens to, started with
  the window by `startCloud`): home publishes `gg.library` (`homeLibraryOf` -> `packLibrary`, no time inside so an
  unchanged list isn't sent) after scans and FX sorting; away, `awayLibrary()` is that list placed on this computer
  (`placeHere`, again when a drive comes or goes) and the processor's `soundsForKits()` / `findSound()` use it, so BUILD
  picks the same samples; kits it picks say `pickedAway`. Saved kits (`gg.kit`) and My Grooves (`gg.groove`) go both
  ways through `plan` (a pure step, like Song Savant's `planSongs`), their file text kept exactly
  (`kitstore::saveFromCloud`, `mygrooves::putFromCloud`), a backup first (Kit Backups in app data, My Grooves/Backups).
  Every kit save / delete and My Groove change calls the link (`kitSavedOrChanged`, `kitDeleted`, `groovesChanged`...).
  `testCloud` runs it offline (server 127.0.0.1:9; `cloudtest::editCopy` writes what "came down" into Cloud/gg/sync.json).
- Hearing kits away: `AudioCache::get` asks `render::setSubstitute`'s function (the link's `substituteFor`) when a file
  can't be read: a packed copy (TAKE ON TRIP: `takeOnTrip`, `gg.packed`, FLAC files in Cloud/gg/packed) or a stand-in
  (`Source/core/StandIn.*`: a voice per kind made to the measurements; `testStandIns` checks the analyser hears each as
  the same kind as the real one, and kicks / 808s on its note; `GGTests --engine --standins` runs just that). The entry
  says how it's heard (`Heard`) and goes when the real file is back; the pad render key adds "|away". `Link::heardAs`
  and `standIns (kit)` are quick (nothing is made) for MY KITS' "sketch kit" and Kit Info.
- The CLOUD panel (1.0.40, `Source/ui/CloudPanel.*`, the header's cloud button: lit when on, amber while a clash waits):
  Song Savant's words and buttons (turn on as home / I HAVE A CODE, status, SHOW MY CODE (hidden each time it opens),
  the clash box, SYNC NOW, MAKE THIS MY LAPTOP / HOME COMPUTER, TURN OFF HERE twice). MY KITS: TAKE ON TRIP / ON THE TRIP
  (home), the SKETCH / PACKED tags and "picked away from home". The screenshots write the made-up cloud's copy straight
  into Cloud/gg/sync.json (cloud-off / -join / -home / -laptop, kits-cloud). The manual's "Working away from home".

## Where things are

- `Source/core/Analyzer.*`: what each sound is.
  - `guessFromName` and `catFromTokens`: name and folder words, drum-machine shorthand.
  - `measure`: envelope, ring time, spectrum, flatness, clap bursts, pitch, settled 808 pitch, glide.
  - `classifyAudio`: per-category 0..1 scores.
  - `finish`: name vs audio, open/closed hats, 808 vs kick, loops.
- `Source/core/SoundInfo.*`: the measured fields and the library cache format.
  - New measurements: bump `SoundInfo::currentMeasure` (the scan re-measures older sounds and keeps user marks), and `cacheVersion` in `Library.cpp` if the file layout changes.
  - Rule-only changes: bump `rulesVersion` in `Library.cpp` (cached sounds are re-sorted with no files read).
- `Source/core/Library.*`: background scan, cache (`library.ggl` in AppData), user edits.
- `Source/core/KitGenerator.*`: picks the sounds for each slot.
  - `baseScore` (traits, quality), `contextScore` (kit chemistry: kick vs 808, hats from one pack, toms spread, FX kinds differ).
  - Tuning: to key, or with no key the kick goes to the 808's note.
- KIT SIZE (BUILD > OPTIONS: 17 / 23 / 32 sounds, `KitOptions::kitSize`, `Kit::size`): `Slot` (in `SoundTypes.h`) has 32 kit slots, the first 17 every kit's, then `kick2` ... `fx4` (then the Song FX bank's 8). Never reorder it (ids and numbers are saved). `kitSlots (size)` is a size's slots in the order shown (each second beside its first), `padCountFor` its pads and export files (22 / 27 / 33, notes 36-57 / -62 / -68). Snare 2 and the second toms sit on GM's pads 40, 41, 45, 48: `PadDef::standIn` plays the snare / toms there, tuned or quieter, when the kit has no second sound (so a 17-sound kit exports exactly as before). The rest are on 58 (Kick 2) ... 68 (FX 4); Song Savant's `DrumLanes` should know them. Never loop `numPads` for a kit's files: use `kit.padCount()`. A smaller kit plays a bigger kit's pattern (1.0.37): `fallbackSlot` (Kick 2 -> Kick ... FX 3 -> FX 1, FX 4 -> FX 2 -> FX 1, Perc 4 -> 3 -> 2 -> 1) and `Kit::soundingSlot` (its own sound; else, for a sound the kit's size hasn't got or an empty second sound, the chain; a pad it has left empty on purpose (PERC, FX, LOW END) stays silent), used by `padSound` (after the PadDef stand-ins) and so by `renderPad` (pads beyond the size play the fallback) and the export; `grooveToMidi (..., const Kit*)` moves a note the kit's files don't cover onto the fallback's note (SAUCE's DRAG MIDI with `kitOnSauce`, the export's Groove MIDI). SAUCE: a row's name says "plays Clap" / "no sound" (`laneHintFor`), right-click it for Hear it / Move its hits to... / Clear this row (`moveLane`: the target's steps stay, UNDO). DAW steps with counts use `fillGuideText` tokens ({PADS} {LASTNOTE} {GA_GROUPS} {BANK_B}).
- MANUALLY PICK (1.0.41, a pad's right-click menu and MANUALLY PICK... beside the pad editor's ALTERNATIVES): `KitGenerator::ranked` (every usable sound of the slot's kind, the current one too, `baseScore` + `contextScore` best first; one already on another pad (`inKit`) last; `fit` = 1 - (best - score) / 0.6), the processor's `rankedFor` (the kit's own genre, style and decade) and `pickSound` (sets the pad, then `auditionAfterRender` plays it once `renderKits` has it), `ui/PickPanel.*` (an overlay like the CLOUD panel: search, PUT BACK, DONE / Esc; a click or the arrow keys put the sound on the pad). Screenshots pick-snare / -picked / pick-808.
- "Bass" names and the 808 pad (1.0.41, `rulesVersion` 5): "bass" (not "808", not "sub": `NameGuess::saysSub` is trusted) goes on the 808 pad only if it sounds like one; a note above 150 Hz or a sound that's mostly mids is filed melodic. The 808 pad's `baseScore` adds 0.1 for "808" in the path (`named808`). `testBassAndPick`; the audit scores are unchanged (Dirt 86.3 / 62.8, TDM 87.6 / 69.0).
- `Source/core/KitNames.*`: a fresh name for each kit on every Build, from the style vocabulary, place and mood words in the description, and each kit's standout trait. Re-rolling one kit keeps its name.
- `Source/core/Styles.*`: genres, sub-styles (four directions each), eras, KitOptions.
- `Source/core/SongContext.*` and `References.*`: reading the description, and the artist/song table (and the Song Savant / Key Compass song files).
- IMPORT SONG (1.0.34, the header button that was KEY COMPASS; keep it generic, the owner may sell the app): `Source/core/SongImport.*` reads a bounce (`analyseSong`: tempo, `otherTempo` double / half, key, `keySure`), a MIDI file (`songFromMidi`: tempo, key signature or the notes via `keyFromChroma` (shared with `detectKey`); a 0-sharp major signature can be a DAW default, so the notes decide; a relative major / minor is settled by the first bass note; drums = channel 10, a drum-named track or a "drums:" tag, the busiest 4-bar stretch from a full bar, kept as their own MIDI file for `importMyGroove`; not 4/4: not offered), `.sssong` and `.kcsong`. The processor offers it (`importSongFile` in the background, `offerImport`, `getOfferedImport`, not saved with the song) and nothing changes until `useImport` (a Song Savant song: `useSongSavantSong`, everything and four kits) or `dismissImport`; `saveImportedDrums` makes the My Groove. BUILD's `SongPanel` shows the strip (USE IT, the 88 / 176 tempo pick, DRUMS TO MY GROOVES, X) under the description, and a song Song Savant sends becomes that offer (`checkSongSavant`, "songSavantSeen"). The menu: Song file..., Use my DAW's tempo (plug-in, `dawBpm`), FROM SONG SAVANT / FROM KEY COMPASS only when their songs are there (picked ones apply at once). Files drop on the button and on YOUR SONG.
- `Source/core/SampleRender.*`: trim, tune, length, FX FIT (`fitTo`, `anchorSample`), level matching. `Exporter.*`: the WAV / MPC export and Kit Info.txt.
- `Source/core/Daws.*`: one loading guide per DAW (steps, choke, saving, what the DAW calls note 36), host detection, the "daw" setting ("" = automatic). The manual's `{DAW_GUIDES}` is generated from it, so fix steps there, not in Manual.md.
- `Source/core/Sauce.*` and `Resources/Sauce.md`: the SAUCE write-ups, one `@@ key` section per style id, decade (`era.N`) and decade per genre (`era.N.<genre>`). A new style needs a section (the tests check every one). Plain ASCII, clean words.
- `Source/core/Grooves.*`: the preview grooves (16-step lanes). Swing stays at or under a full triplet: `maxSwing` (0.5) caps the grooves, both sliders (SAUCE's and BUILD's, 50-66%) and the player; `swingToPercent` / `swingFromPercent` convert (66% is exactly a triplet); the SAUCE tables must hold each groove's swing and the style's tempo (a test checks). Perc lanes: Perc 1 gets the style's first perc choice (the tambourine in country, rock and worship), so give it the part that instrument plays (2 and 4), and the shaker part to Perc 2. `swingEighths` makes a groove swing its 8ths (the country Shuffle). Step editing (`stepHits`, `withStep`, `nextLevel`) backs the SAUCE grid. Pattern MIDI is on channel 1, with a text event `midiDrumsTag` ("drums: Groove Grabber's pads"), one track in a format 1 file (never format 0: Cubase dissolves those by channel and adds an empty "SysEx Data" track for every pattern dropped in; fixed in 1.0.39, a test checks). `grooveFromMidi` reads a dropped pattern back (SAUCE's drop target, `importMyGroove`: a My Groove): Groove Grabber's pads when the file's "drums:" text says so (Song Savant writes "drums: <its kit's map>" too), General MIDI otherwise; 16ths with rolls kept, swing found, up to 4 bars. Keep the two apps' tags in step (Song Savant's `Source/core/DrumLanes.*`).
- `Source/core/MyGrooves.*`: patterns saved as your own ("my.<uuid>" ids, one .gggroove JSON file each in Documents/Groove Grabber/My Grooves, loaded once per run). The processor's `getGroove` resolves them; a deleted or missing one falls back to `firstGroove()`. Edits to one never touch its file: they wait in `grooveEdits` (CHANGED) until `saveGrooveChanges` (SAVE) or SAVE AS COPY. Every save over, rename and delete first copies the groove to My Grooves/Backups (`backups()`, `restore()`): the owner lost a favourite groove to edit-then-rename in 1.0.15, so keep it that way.
- A My Groove keeps the kit it was saved with (`Entry::kit`, "kit" in its file; SAVE keeps it, a pre-1.0.29 groove without one gets the kit playing). SAUCE can play a groove "with its original kit" (MY GROOVES submenu, MY KITS OPEN, the KIT row's ORIGINAL): that kit is the processor's `sauceKit` (`setSauceKit`, `kitOnSauce`), rendered apart from BUILD's four and played only while SAUCE shows (`setSauceShowing`, `updatePlayerKit`). Never copy it into `kits`: the owner wants BUILD's kits left alone. Showing any other pattern drops it.
- SAUCE's BLANK is a built-in groove ("blank", two empty bars, last in `allGrooves`). Its rows are the active kit's sounds (`lanesFor`). Swing is part of an edit: `editGroove (id, hits, swing)` / `setGrooveSwing`, saved in the state as "grooveSwing" (id -> swing) beside "grooveEdits" (id -> hits, the format 1.0.9-1.0.18 read, so older versions still open the song), and `mygrooves::update` takes it. SAUCE's timeline (the count over the grid) seeks with `KitPlayer::seekGroove`; the grid's cue is where Play starts.
- COACH MY BEAT (SAUCE, `Source/core/Coach.*` + `ui/CoachPanel.*`): rules, no outside service. `coachBeat` compares a pattern with the style's own grooves (`sauceGrooves`) and its SAUCE table (`sauceTable`: tempo / swing ranges). It suggests adding something only when ALL the style's grooves have it and removing something only when NONE do, so a style's own grooves get no tips (a test checks all of them) and every TRY IT must clear its own tip (a test breaks every style's grooves and checks). Tips: a direct `title`, a `why`, `steps` (lit on the grid), `fixHits` / `fixSwing` (applied with `editGroove`, so UNDO works). ON PURPOSE ids are kept by the processor (`getCoachOnPurpose` / `setCoachOnPurpose`): a My Groove's in the settings ("coachOnPurpose", every song, cleared when it's deleted), any other pattern's in the song's state.
- Bars and half / double time (1.0.35): `gg::maxBars` (4). `withBars` (a new bar copies the bar a whole repeat before it, `barPeriod`, so A B -> A B A -> A B A B), `halfTime` / `doubleTime` / `withTimeFeel` (the kick, snare and the rest spread out or squeeze in and play twice; `keepsPace`: the hats and ride stay as they were; `onGrid` puts each step's hits back as the grid has them, 1 to 3). An edit keeps its length (`editGroove (id, hits, swing, bars)`, bars 0 = as it is; state "grooveBars" beside "grooveEdits" / "grooveSwing"; `mygrooves::update` takes bars; SAUCE's undo `Snapshot` has bars). SAUCE: - / + beside "N BARS" (`PatternGrid::onBars` -> `setGrooveBars`), HALF TIME / DOUBLE TIME (`setGrooveFeel`; half only up to 2 bars). BUILD: OPTIONS > TIME (`setTimeFeel`, state "timeFeel"): `buildGroove()` is BUILD's groove with the feel, played by `playBuildGroove` (the transformed copy is `feelGroove`, retired like an edit; SAUCE plays patterns as they are and calls `playBuildGroove` when it hands the player back) and used by the export and HEAR IT IN TIME.
- HALF SPEED (1.0.36): `Groove::halfSpeed`, each step an 8th (a beat from another app's half-time grid, typed in box for box at the song's tempo). Hits stay in grid beats; `speedFactor()` (2) and `playedBeats()` stretch them where time matters: `KitPlayer` (scheduleGroove works in grid beats, `getGrooveBeat` and `seekGroove` are grid beats, the internal clock and Follow DAW are time beats), `grooveToMidi` (so DRAG MIDI and the export), the coach (tempo / 2), SAUCE's DRAG MIDI label. Kept by edits (`editGroove`'s halfSpeed, -1 = as it is; `setGrooveHalfSpeed`; state "grooveHalfSpeed"), My Grooves ("halfSpeed" in the file, `update`'s halfSpeed), SAUCE's undo `Snapshot`; `withBars` / half / double time copy it. SAUCE's grid counts 1 & 2 & with a bar line every 8 steps. SAUCE has two rows under the grid (`timeBar`: SWING, HALF TIME, DOUBLE TIME, HALF SPEED; `editBar`: the tag and hint, SAVE..., + ADD DRUM, UNDO, RESET, and the name box while naming).
- Edited grooves live in the processor (`editGroove` / `resetGroove` / `getGroove`, saved in the state as "grooveEdits"). The player holds a raw pointer, so a replaced edit is kept in `retiredGrooves` for a while; always fetch grooves through `getGroove`, never keep a `const Groove*` to an edit.
- `Source/core/Fx.*` and `Resources/Fx.md` (FX tab, `ui/FxPage.*`, 1.0.30): the FX kinds (`fx::Type`, grouped Build-ups / Hits / Falls and moves / Textures / Accents), `fromName` (name and folder words), `measureShape` + `fromShape` (the whole sound, up to 30 s: peak position, brightness and pitch trend, wobble, clicks, gaps, steadiness, low end), the fit table (`fitFor`: genres great / fits, good / off decades), `place` (HEAR IT IN TIME: build-ups end on a downbeat, hits start on one, whooshes peak on one) and `Catalog` (a `SharedResourcePointer` on the processor: types the library's FX sounds in the background, kept in AppData `fx-types.json`, apart from the library cache; "It's really a..." sets `byUser`). Every type needs an `@@ <typeId>` section in Fx.md (a test checks), plain ASCII, clean words. The tests synthesise every kind (`TestSounds`: reverseCymbal ... horn) and must tell them all apart by sound. The analyser files a long single build (a riser with no name) as FX, not a loop, and words only an effect has ("swell", "sub drop", "air horn"...) beat a drum word in the same name. Tabs: page numbers stay (0 BUILD, 1 LIBRARY, 2 MY KITS, 3 SAUCE, 4 FX); `HeaderBar::tabOrder` sets the order shown, and the tabs shrink to fit a narrow window.
- The Song FX bank (1.0.31): `Slot` sfx1..sfx8 after fx4, pads 69..76 (`numPads` 41, `firstBankNote`), `isBankSlot`, `bankSlot`, `bankSizeFor` (17 -> 4, 23 -> 6, 32 -> 8), `Kit::bankCount` / `bankUsed`. Not in `kitSlots`, so the generator never fills them. The processor owns the bank (`songFx`, 8 SlotStates, state "songFx"): `pushSongFx` copies it into every kit (the ones its size has; never locked), `kitChanged` pulls knob edits back (`pullSongFx`), `setSlotSound` on a bank slot goes to `setSongFx`. FX tab: ADD TO SONG FX (`addSongFx`, REMOVE when it's there), PUT ON THIS KIT (`putOnKit`, `freeKitFx`). BUILD's PadGrid has the SONG FX row (amber, "+N waiting"). Export: a "Song FX" folder (1 to the last used, gaps silent), the MPC program's pads 34 up, Kit Info, and `Daws::songFxStep` per DAW. Song Savant's DrumLanes maps 69..76 from Groove Grabber's pads to "perc".
- FX FIT and key tuning (1.0.32): a SlotState's `fitBars` (0 / 1 / 2 / 4 / 8), `fitAnchor` (0 its end, 1 its peak, 2 its start on the bar line) and `fitStretch`, saved as "fit" / "fitAnchor" / "fitStretch" only when fitted. Always set them with the processor's `setFit` (it takes the anchor and stretch from the kind, `fx::fitSettings`). `render::fitTo` (in `render::sound`, after LENGTH, before the level step) trims from the front (or cuts the end, start anchor) or stretches with Signalsmith Stretch (MIT, header-only in `ThirdParty/` with Signalsmith Linear; notices in THIRD_PARTY_NOTICES.txt), at most x4, then pads silence so the anchor lands exactly `fitBeats` in. The pad cache key includes the fit and the kit's bpm (`renderCached`). Tuning: `fx::keyTune` (only a steady pitch, `hasSteadyPitch`: hits to the root within 6 st, the rest to the nearest scale note), `fxTuneFor` (key and "Tune ... to key" on), `retuneFx` on setKey, generate, regenerate, the option's toggle and a catalog change; it goes in the FX pads' `autoTune`. FX tab: the FIT row (per effect, this session), "Fit" and "Key" lines; HEAR IT IN TIME, ADD, PUT and DRAG take the fit. DRAG of a fit or tuned effect writes `Documents/Groove Grabber/FX Renders/<name> (2 bars at 90 BPM, +1.0 st to Am).wav` (`fxFileToDrag`); as it is, the original. BUILD's pad editor has FIT (a menu) on FX pads.
- `Source/core/Harvester.*`: cutting hits out of a drum bounce (audio-only classification).
- `Source/ui/*`: pages (Build, Library, My Kits, Sauce), ExportPanel (the FOR picker and the DAW's steps), HelpPanel (in-app manual and About; its `DocView` also renders SAUCE), Theme.
- The window zooms (1.0.25): everything sits in the editor's `content`, laid out at the window's size divided by `ggui::zoomFor` (1 up to 1440 x 920, then the smaller of width / 1440 and height / 820) and scaled up by a transform, so a big window has bigger words. Lay pages out in their own bounds, never the editor's. Give a popup menu its component (`withTargetComponent`) so it opens at the same zoom, and draw any cached picture at `g.getInternalContext().getPhysicalPixelScaleFactor()` so it stays sharp. Song Savant 1.8.0 does the same.
- `Tests/`:
  - `TestMain.cpp`: engine tests, plus a synthetic library from `TestSounds.cpp`, which must stay at 45/45 classified.
  - `TestScreens.cpp`: screenshots.
  - `TestHost.cpp`: `--host` and `--classify`.

## The video tutorial

`bash tools/tutorial/make.sh` makes "Groove Grabber Tutorial.mp4" (about 7.5 minutes, eight chapters: sounds, describe or import (OPTIONS > TIME, IMPORT SONG with a made-up "Late Night Sketch.mid"), generate, export, SAUCE (bars, HALF TIME, HALF SPEED), MY GROOVES and COACH, FX, MY KITS):
- `GGTests --tutorial DIR` (`Tests/TestTutorial.cpp`) runs the real window at 1920 x 1080 through the workflow on a made-up sample library and saves each step as a picture, with where its buttons are (`frames.json` "marks"), plus `beat.wav` (the first kit playing the groove). Menus are drawn with the look and feel's menu drawing: a real popup closes itself at once under xvfb.
- `tools/tutorial/script.py` is what's said and shown: a line of narration, the frames, where the cursor clicks, what's lit, where the camera moves in. Change it when the UI or a feature changes, and keep it accurate and clean. A page's marks come from its widgets or its own `tutorialArea` getter (FX: `FxPage::tutorialArea`; paint the page before reading an area that depends on what's drawn). The demo library has an effects pack ("Hit Factory FX") for the FX chapter.
- `tools/tutorial/make_video.py` adds the cursor, highlights, subtitles, title and chapter cards, the narrator (Piper, offline; LJ Speech is public domain, check any other voice's licence), then ffmpeg makes the MP4. The voice is alone by default: the owner heard the demo kit's beat (synthetic noise drums) as static under it, so `--music` puts it back only on request. Piper is made at `--volume 0.8` so its lines don't clip. `--preview 12,60` writes stills, `--schedule` lists when each part starts.

## Checking the sound sorting on real samples

`tools/audit/` scores the analyser against about 1,900 labelled drum-machine and kit one-shots. They come from tidalcycles/Dirt-Samples and ritchse/tidal-drum-machines (not shipped, downloaded on demand):

```
bash tools/audit/fetch.sh && python3 -I tools/audit/label.py   # once (AUDIT=/tmp/gg-audit by default)
bash tools/audit/run.sh                                         # after building GGTests
```

At 1.0.7 the scores were:

| Set | With names | From sound alone |
|---|---|---|
| Dirt | 86.7% | 62.8% |
| TDM | 87.6% | 69.0% |

Before the 1.0.7 audit they were 61–79% with names and 34–37% from sound alone. Don't let a change lower them. Keep the synthetic 45/45 too. `score.py ... -w` lists the misses.

## Things learned the hard way

- Build used to keep each kit's old name forever, so names from old saved sessions stuck. Names are now set in `GrooveGrabberProcessor::generate` via `nameKits`.
- 808s with a pitch drop or slide read 2–8 semitones sharp from a single pitch window. Tune by the note they settle on (the `measure` windows), and don't let one window decide.
- Spectral flatness over empty top octaves (8-bit and band-limited samples) reads "tonal": measure it only over the band the sound covers.
- Plain noise flutters, so the old burst counter called noisy snares claps. A burst needs a real gap (−6 dB and back up).
- Ring time has to stop above the hiss floor, or hissy closed hats read as open.
- Never keep fonts (`Typeface::Ptr`), images, timers or threads in statics. In a DAW, JUCE shuts down when the last Groove Grabber in the project closes, but a static lives until the DAW unloads the plug-in at quit. Releasing fonts or images there froze Cubase on quit (1.0.12, fixed in 1.0.13: `Fonts` is a `DeletedAtShutdown` singleton, the badge comes from `ImageCache`). The Windows `--host` test now unloads the plug-in the way a DAW does at quit, with a 30-second watchdog.
- "808" alone in a name can be the drum machine ("808 Cow", "TR-808 Kit"), not the bass.
- DAWs spread a multi-file drop differently: Groove Agent needs the lowest of three drop icons (C1 is in pad group 3, files 13-28 go to group 4, 29-33 to group 5), Studio One's Impact needs Shift, Live / Bitwig / Logic spread on their own, FPC, REAPER's RS5K and Kong layer instead. Pro Tools can't load the plug-in (AAX only). Note 36 is C1 in most DAWs, C2 in REAPER, C3 in FL Studio.
- FL Studio's FPC finds samples by file name, so FL exports name each file "01 Kick - <kit>.wav" and skip the MPC program (it can only name 16-character files). Other DAWs keep "01 Kick.wav".
