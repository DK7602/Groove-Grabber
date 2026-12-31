# Groove Grabber manual

## Welcome

Groove Grabber builds four drum kits for the song you're making, using only the sounds you already own. You describe the song, it picks kicks, 808s, snares, claps, hats, toms, cymbals, percussion and FX that fit together, tunes them to your key, matches their levels and exports the kit ready for your DAW's drum sampler (Groove Agent, Drum Rack, FPC, Drum Machine Designer, Impact and more). The SAUCE page shows how the drums go in your style, so you can build the parts too.

This manual covers version {VERSION}. Groove Grabber runs as a plug-in in your DAW (VST3, AU on Mac) and as a standalone app. Open this manual any time with the **?** button in the header or the **F1** key.

The workflow in seven steps:

1. **LIBRARY:** point it at your drum folders once. It listens to every sound and remembers it.
2. **BUILD:** describe the song in your own words (genre, decade, feel, tempo, key, even an artist or song).
3. **GENERATE KITS:** get four kits, each a different take on that style.
4. **Edit:** lock the pads you love, regenerate the rest, swap in alternatives, tweak each pad.
5. **EXPORT:** a numbered folder you drop straight onto your drum sampler's first pad, with steps for your DAW.
6. **SAUCE:** how the drums are played in your genre, style and decade, with patterns to play, edit and drag into your DAW.
7. **FX:** your effects by kind (risers, impacts, tape stops, scratches...), with where each fits and how it sounds in time with your beat.

## Install and first run

Run the installer for your system, open your DAW, rescan plug-ins, then add Groove Grabber to an instrument track. It's an instrument, so it takes MIDI in and plays audio out.

| System | What installs | Where |
| --- | --- | --- |
| Windows | VST3 plug-in | C:\Program Files\Common Files\VST3\Groove Grabber.vst3 |
| Windows | Standalone app (+ optional desktop shortcut) | C:\Program Files\Groove Grabber |
| Mac | Audio Unit (Logic Pro, GarageBand) | /Library/Audio/Plug-Ins/Components |
| Mac | VST3 plug-in | /Library/Audio/Plug-Ins/VST3 |
| Mac | Standalone app | /Applications |
| Linux | VST3, LV2 and app (run install.sh) | ~/.vst3, ~/.lv2, ~/.local/bin/groove-grabber |

The Windows and Mac installers let you choose the parts. Pick "Plug-in + standalone app" if you're not sure. To update, run the new installer over the old one: your library, settings and saved kits stay.

**Standalone app:** open the gear menu (top right), choose **Audio / MIDI settings...** and pick your audio device. A MIDI keyboard or pad controller plugged in plays the pads.

**First run:** the app opens on the LIBRARY page. Add your drum folders there before building kits.

**Where your files live**

| What | Where |
| --- | --- |
| Exported kits | Documents\Groove Grabber\Exports\<genre>\<kit name> |
| Patterns dragged from SAUCE | Documents\Groove Grabber\Sauce MIDI |
| My grooves | Documents\Groove Grabber\My Grooves |
| Backups of your grooves (before each save, rename or delete) | Documents\Groove Grabber\My Grooves\Backups |
| Saved kits | Documents\Groove Grabber\Kits\<genre> |
| Harvested hits | Documents\Groove Grabber\Harvested |
| Your own recordings | Documents\Groove Grabber\My Recordings |
| Settings and the library memory | AppData\Roaming\Groove Grabber (Mac: ~/Library/Application Support/Groove Grabber) |

## The screen at a glance

Everything sits on five pages under one header bar. Hover over almost anything to see a tip.

**The header, left to right**

| Control | What it does |
| --- | --- |
| Logo | Click to switch between the dark and light look |
| BUILD / SAUCE / FX / MY KITS / LIBRARY | The five pages |
| KEY | The song's key. The kick, 808 and toms are tuned to it. Minor keys are listed first, then major. A black key shows both its names, sharp and flat (C#/Db Minor, A#/Bb Major), so pick it whichever way you know it. You can also type the key in your description either way ("in Eb minor", "Bbm", "key of F#"). |
| BPM | The song's tempo. Drag up or down, scroll, or double-click to type. |
| IMPORT SONG | Brings in your song: its key and tempo from a bounce or a MIDI file from your DAW (and the MIDI file's drums), everything from a Song Savant song, a Key Compass song, or (in a DAW) your project's tempo. Drop a file on it too. See IMPORT SONG: bring in your song. |
| Cloud | Working away from home: your kits and grooves on your laptop too (lit when it's on, amber when it needs you to choose). See Working away from home. |
| ? | This manual (also the F1 key) |
| Gear | Settings: audio / MIDI (standalone app), export format and folder, the manual, About |
| Sun / moon | Light / dark look (same as clicking the logo) |

**The pages**

- **BUILD:** describe the song, generate the four kits, edit pads, save and export. It's where you spend most of your time.
- **LIBRARY:** your sound folders, scanning, Harvest Hits, and a searchable list of every analysed sound.
- **FX:** your effects by kind, with where each fits in your genre and decade, a tip on where it goes, and HEAR IT IN TIME.
- **MY KITS:** kits you saved, plus recent ones, filed by genre and searchable.
- **SAUCE:** how the drums go in a genre, style and decade: the patterns (which you can edit), and how to play and program them.

The app opens on LIBRARY the very first time (nothing to build with yet) and on BUILD after that. The window can be resized from the bottom-right corner. Make it bigger than the size it opens at (or maximise it) and everything grows with it: the words, buttons and pads are easier to read on a big screen, and shrink back when the window gets smaller. The standalone app's window also has a maximise button between minimise and close (or double-click its title bar).

## LIBRARY: your sounds

Add your drum folders once. Groove Grabber listens to every sound, works out what it is and how it sounds, and remembers it, so only new files are analysed after that.

**Adding folders**

- **+ ADD DRUM FOLDER** adds a folder of drum kits or one shots. Sub-folders are included, so you can add a whole "Drums" or "Samples" folder in one go.
- **+ MY RECORDINGS** adds a folder of hits you recorded yourself.
- You can also drag folders from Explorer or Finder straight onto the page.
- **RESCAN** looks for new, changed or removed files. Only new ones are analysed.
- After an update that measures sounds in a new way, the first scan goes through your whole library once more ("Updating the analysis..."). Your favourites, never-use marks and the types you set by hand are kept.

Scanning runs in the background on at most half your computer's cores, so your session keeps playing. A progress bar shows how far it's got.

**Your sound folders** (the list on the left) shows each folder with:

- a **type** (Drum Packs, One Shots, My Recordings, Sample Snagger, Harvested). The BUILD page can include or leave out each type.
- an **on / off switch** to stop using a folder without removing it.
- a **remove** button. Your files are never touched.
- a **show folder** button.

Three folders are added for you: My Recordings, Harvested, and your Sample Snagger library (Documents\Sample Snagger\Samples) if you have one.

**What it learns about each sound**

- **Type:** Kick, 808, Snare, Clap, Rim, Closed Hat, Open Hat, Tom, Crash, Ride, Perc or FX. It uses the sound itself plus clues in the file and folder names, including drum-machine shorthand (BD, SD, CP, CH, OH, LT, MT, HT, CY, RS, CB). From the sound alone it tells a kick from a tom by its note and its sub, a clap from a snare by the clap's separate bursts, and a closed hat from an open hat and an open hat from a crash by how long each one rings.
- **"808" in a name:** "808 Bass" or a folder of 808s is the bass; "808 Snare", "808 LT" or a "TR-808" kit folder is the drum machine's own sound.
- **"Bass" or "Sub" in a name:** many kit packs call their 808s that, so they can go on the 808 pad. A "Sub" is trusted (the word is about the low end). A "Bass" goes on the 808 pad only if it sounds like one, a low note with most of it in the low end: a higher bass note (above about D3) or one that's mostly mids is an instrument's, filed as Vocal / Melodic and never put in a kit. When two sounds fit the 808 pad about as well, the one its pack calls an 808 wins. Right-click a sound and pick "It's really a..." if you disagree.
- **Character:** punch, warmth, brightness, room, vintage, aggression and live feel.
- **Pitch** (the NOTE column), length, and problems such as clipping or hiss. An 808 that drops from an octave up or slides into its note is tuned by the note it lands on.

Loops and vocal or melodic sounds (vocal chops, keys, guitar phrases) are recognised and **left out of kits automatically**, so a pack that mixes drums with loops is fine.

**The sounds list** (right side)

- Search by name, pack or folder, or click a type chip (ALL, KICK, 808...) to filter.
- Click a column heading to sort. Click a sound to hear it.
- Right-click a sound for more:
    - **It's really a...** fixes a wrong type. Your fix sticks, even after a rescan.
    - **Favourite** makes it get picked more often.
    - **Never use this sound** keeps it out of every kit.
    - **Put it on the selected pad** swaps it into the kit you're editing.
    - **Show the file** opens its folder.

**HARVEST HITS** (the drop zone at the bottom left)

Drop a drums-only bounce, a drum stem or a break here. Every hit is found and sorted, and the cleanest soft, medium and hard version of each is kept in Documents\Groove Grabber\Harvested. Harvested hits are used in kits like any other sound. Audio with vocals or music on top harvests poorly, because those parts come along with each hit.

## BUILD: describe your song

Type what you're making in plain words in the YOUR SONG box, and the genre, style, decade, sliders, tempo, key and options set themselves. Press Enter to generate straight away.

Examples that work:

- "dark 90s boom bap, punchy but warm, vinyl vibe, 88 BPM in A minor"
- "80s pop rock, big gated drums"
- "modern country rock, 108 BPM, live drums with a little hip-hop influence"
- "like Dr. Dre" or "Metro Boomin type beat"

**What it reads from your words**

| You type | It sets |
| --- | --- |
| A genre: trap, hip-hop, rap, r&b, pop, rock, country, worship, gospel, edm, house, lofi, cinematic... | The genre |
| A style: g-funk, boom bap, uk drill, phonk, honky tonk, pop rock, hard rock, neo soul, drum and bass... | The style within the genre |
| A decade: 60s, 70s, 80s, 90s, 2000s, 2010s, today | The era (and, with just a genre, the style that decade is known for: "80s pop" = Synth Pop) |
| modern, new, latest, contemporary, new school | Today, when no decade is named ("modern rap", "new country"). A decade you name wins: "a modern take on 90s boom bap" stays 90s. "New" in a name (New York, New Orleans, new jack swing, new wave) isn't read as today. |
| Feel words: punchy, warm, dark, bright, roomy, dry, dusty, vintage, clean, modern, hard, heavy, smooth, gated... | The character sliders. "Not too bright" works too. |
| live, acoustic, programmed, drum machine, hybrid | Live feel |
| 808, no 808, fx, risers, lots of percussion, no percussion, minimal | The options |
| "92 BPM", "A minor", "key of F#" | Tempo and key |
| "...with a little trap influence" | Blends in a touch of a second genre |

The small blue line under the box shows what it understood, for example "90s - Hip-Hop - West Coast / G-Funk - punchy - 92 BPM". If a word you meant isn't there, it wasn't recognised.

**Genre, era and style boxes**

Under the description are three drop-downs: genre, era ("Any era" or a decade) and style. The style list changes with the genre, and its first entry is "General" for that genre. You can type, pick, or both:

- Picking a genre keeps a style you typed for it. "90s g-funk" then Hip-Hop stays West Coast / G-Funk.
- Picking a decade shifts all the sliders toward that era's sound but keeps your own slider tweaks.
- Picking a style sets the four kit directions, the tempo and the preview groove.

**Artists and songs**

Name an artist or a song and kit 1 takes their sound: "like Dr. Dre", "Still D.R.E.", "Bon Jovi drums", "Morgan Wallen", "Kirk Franklin", "Hillsong". Hundreds of artists and producers and about 90 songs are built in, covering every genre.

- **It knows how their drums are known to sound**, not the recordings themselves. It sets the style, the decade and the sliders, and makes their signature direction kit 1, then picks the closest sounds in your library.
- **The genre you pick decides which side of an artist you get.** Post Malone with Country picked gives his country sound; with Trap picked, his trap sound.
- **An artist from another genre lends their decade and feel.** "Dr. Dre" with Rock picked gives a punchy, dry 90s rock kit with a little hip-hop in it.
- **A genre typed in the box wins over the artist's own.** "Dr. Dre style rock song" stays Rock.
- **Names that are everyday words need a cue:** "like Future", "Prince type beat", "in the style of Queen". Otherwise "future bass" would mean the rapper.
- Names it doesn't know are ignored. For the real drums of a specific song, harvest them (see Working with Song Savant and Sample Snagger).

## BUILD: kit character and options

The sliders and switches under the description fine-tune what the four kits aim for. They start where your style, decade and words put them, and you can move any of them before you generate.

**KIT CHARACTER sliders** (0 to 100; double-click a slider to reset it to the middle)

| Slider | Low | High |
| --- | --- | --- |
| Punch | Soft, slow attacks | Sharp, fast attacks |
| Warmth | Thin | Full low-mids |
| Brightness | Dark | Crisp top end |
| Room | Short and dry | Long and roomy |
| Vintage | Clean and modern | Dusty, vinyl, sampler grit |
| Aggression | Gentle | Hard and compressed |
| Live Feel | Programmed, drum machine | Real, acoustic drums |

Moving a slider shifts all four kits the same way, so each kit keeps its own personality.

**OPTIONS**

| Option | Choices | What it does |
| --- | --- | --- |
| KIT SIZE | 17, 23, 32 | How many sounds each kit holds. **17** (the default): one of each kind. **23:** two kicks, two 808s, two snares, two closed hats, two open hats and three FX, plus one each of clap, rim, crash, ride, the three toms and three percussion. **32:** two of everything, four percussion and four FX. Each second sound is a different one of its kind, not a near twin of the first. It takes effect when you press GENERATE KITS. A pattern made on a bigger kit still plays on a smaller one: a second sound the kit hasn't got plays its first (see Patterns on a smaller kit). |
| FEEL | Auto, Live, Hybrid, Prog | Auto lets the style decide. Live = real drums, Prog = drum machines, Hybrid = a mix. |
| LOW END | Auto, Kick, Kick + 808 | Just a kick, or a kick and an 808. Auto follows the style (trap and G-Funk use an 808, rock doesn't). |
| PERC | Auto, 0, 1, 2, 3 | How many percussion pads (shaker, tambourine, conga...). Auto follows the style; a 23-sound kit fills its 3 percussion pads and a 32-sound kit its 4. |
| TIME | Half, Normal, Double | How BUILD's groove plays, at the same BPM. **Half** time spreads the kick, snare and the rest over twice the length (the snare moves from 2 and 4 to 3), so a 2-bar groove plays as 4; **Double** time plays them twice as fast (the same number of bars). The hats and ride keep their pace either way. The export's Groove MIDI file goes the same way. The pattern itself doesn't change (to change it, use HALF TIME / DOUBLE TIME on SAUCE). Saved with your song. |
| FX / sound effects | On / off | Fills the FX pads (two, three or four, by the kit size) with different kinds: a build-up (riser, reverse), an impact, a texture (vinyl, noise) or an accent (scratch, stab, laser). Off leaves them empty. LOW END works the same way: with Kick only, a bigger kit's two 808 pads stay empty too. |
| Tune kick, 808, toms, FX to key | On / off | Tunes the 808 to the song's root, the kick to the root or fifth when it's close, the toms to notes of the scale, and effects that hold a clear note (a boom, a zap, a horn) to the key; noise effects are left alone. With no key set, the kick is still tuned to the 808's note (or its fifth), so the low end agrees. |

**USE SOUNDS FROM**

One switch per kind of folder: Drum Packs, One Shots, My Recordings, Sample Snagger, Harvested. The number beside each is how many usable sounds it holds. Turn kinds off to build kits from only some of them, for example only Harvested to build from hits you harvested from one song.

**Generating**

- **GENERATE KITS** builds four kits. Pads you've locked stay put.
- The **dice button** (Surprise me) builds four wilder kits that take more chances.

## Generating and editing kits

You get four kits across the top of the BUILD page, each a different take on your style. They're steered apart on purpose, so they don't share their main sounds.

**Kit names** are new every time you generate. They come from your style, the places and moods you typed ("westcoast", "rainy", "summer", "late night") and each kit's own sound: the darkest kit gets a dark name, the dustiest a dusty one. "trap, westcoast" might give Westside Pulse, Diamond Lowrider, Compton Roll and Golden Hour Crenshaw. Under each name is a three-word description of its sound. Re-rolling one kit keeps its name, and you can rename a kit when you export it.

**On each kit card**

- Click the card to make it the kit you're editing.
- **Play** hears it play the preview groove at your tempo. Every kit is level-matched, so a louder kit never wins just for being louder.
- **Circular arrow:** new sounds for that kit's unlocked pads.
- **Heart:** saves it to MY KITS.

**The pads (KIT EDITOR)**

The kit you're editing shows its pads: Kick, 808, Snare, Clap, Rim, Closed Hat, Open Hat, Crash, Ride, three toms, three percussion and two FX. A 23- or 32-sound kit (KIT SIZE) shows them in rows of 8, each second sound beside its first: Kick, Kick 2, 808, 808 2, Snare, Snare 2... Each pad shows its waveform, file name and how far it was tuned to the key ("KEY +3.5"), or to the 808 when no key is set ("TO 808 +1.2"). Kick, 808 and tom pads also show the note they play now, tuning and all ("A0  KEY +6.0"; on a 32-sound kit's smaller pads "A0  +6.0"), named the way Cubase names notes (note 36 is C1). Point at a pad to see the note in the file and the one it plays.

**Tuned to your key, swaps too.** With a KEY set and "Tune kick, 808, toms, FX to key" on, every kit is tuned when it's made, and so is every sound you put on a pad afterwards (USE, Manually pick, or a file dropped from your library). Groove Grabber tunes a sound by its note: it listens for it, and when it can't tell (a distorted 808, one that slides) it reads the note from the file's name, the way most packs label them: "808 10 - D#", "Kick_F#1", "808 Bb", "Sub (E)", "808 - A". A name that says a sharp or a flat, or "Am", "key of G", wins over what it heard; a lone letter is only used when it couldn't hear the note ("Kick A" and "Kick B" are usually two takes, not notes). The pad editor says "plays A0 (D#1 in the file), its note read from its name". A pad with no clear note and none in its name says "no clear note, so not tuned to the key": turn its TUNE knob by ear. Pads in your songs that were left untuned this way are tuned when the song opens.

- **Click a pad** to hear it and open it in the pad editor below.
- **Drag a pad into your DAW** to use that one sound on its own.
- **Drop a sound file on a pad** to replace it with your own.
- **The lock icon** on a pad keeps it when you regenerate.
- **Right-click a pad** for Manually pick..., Lock, Show the file, Favourite, Never use this sound again, Reset and Clear.

**Manually pick** (right-click a pad > Manually pick..., or MANUALLY PICK... beside the pad editor's ALTERNATIVES) lists every sound in your library of that pad's kind, the best fit first: for the kit's genre, style and decade, and for the sounds already on the kit (a kick that leaves room for the 808, toms that step apart, hats from one pack...). Each row shows its name, its pack and folder, its note (kick, 808 and toms) and length, and how well it fits (Top fit, Good fit, OK, Far off). **Click one** and it goes on the pad and plays, tuned and trimmed like the rest of the kit, so you can click down the list (or use the arrow keys) until one sounds right. **ON THE PAD** marks the one it has now, **WAS ON THE PAD** the one it had when you opened the list, and a sound already on another pad says so and comes last. Type in the search box (or just start typing) to find a name, pack or folder. **PUT BACK** returns the sound the pad had; **DONE** (or Esc) closes the list. It works on an empty pad too, and on the Song FX pads.

**SONG FX** (the slim row under the pads) holds the song's own effects: the risers, impacts, tape stops and so on you add from the FX tab with ADD TO SONG FX. They belong to the song, not to one kit, so all four kits play them, and GENERATE KITS, REGENERATE and loading a kit never change them. They're saved with your song (your DAW project). They play on notes 69 and up (A3 in Cubase's naming), past any kit's own pads: a 17-sound kit has 4 Song FX pads, a 23-sound kit 6 and a 32-sound kit 8. The bank always keeps all 8, so if you switch to a smaller KIT SIZE the extra ones wait ("+4 waiting") until you switch back. Click a Song FX pad to hear it and shape it in the pad editor (tune, start, length, gain, reverse, FIT): the change goes to every kit. Drop a file on it to replace it, or right-click > Clear this pad. Song FX pads have no lock: they're kept anyway. A kit you load from MY KITS brings the Song FX it was saved with only when your song has none yet.

The buttons above the pads act on the whole kit: **REGENERATE** (new sounds for every unlocked pad), **LOCK ALL**, **SAVE KIT** and **EXPORT**.

**The pad editor** (bottom panel)

- A large waveform, a play button, and notes such as "level matched", "tuned +3.52 st to Am", the sound's note, and any hiss or vinyl noise.
- **TUNE** (on top of the key tuning), **START** (skip the start of the sound), **LENGTH** (shorten it with a fade) and **GAIN** (on top of the level matching). Double-click a knob to reset it.
- **REVERSE** and **LOCK**.
- **FIT** (FX pads only: FX 1 to 4 and Song FX): click it to make the effect 1, 2, 4 or 8 bars at the kit's tempo, or as it is. A build-up ends on the bar line, a hit starts on it, a whoosh peaks on it (see FX: your effects). It's lit while a FIT is on, and the notes say "fit to 2 bars at 90 BPM".
- **ALTERNATIVES:** five other sounds that fit the rest of this kit. Click one to hear it, **USE** to swap it in. **MANUALLY PICK...** shows all of them (see Manually pick, above).

**The groove bar** (very bottom)

- **Play / stop** the preview groove with the selected kit. The **Space bar** does the same.
- **Groove** picks the preview pattern. Each style has its own, and it plays at the song's BPM. Your own grooves are listed under MY GROOVES.
- **EDIT IN SAUCE** opens the groove you picked on the SAUCE page, to change it, save it as your own or drag it into your DAW.
- **SWING** for the preview, from 50% (straight) to 66% (a full triplet), the same as SAUCE's. Point at it to see the value; double-click it for straight. **VOL** sets the preview's volume.
- **Follow DAW:** while your DAW plays, the groove locks to its timeline, so you hear the kit inside your song.

**Playing from MIDI:** the pads answer MIDI notes 36 to 57 (C1 to A2), the same layout as the export (see the Quick reference card). Closed, pedal and open hats cut each other off like a real hi-hat.

## Saving kits and MY KITS

Press the heart on a kit card, or **SAVE KIT** above the pads, to keep a kit. It keeps its name, sounds, pad settings, locks, style, decade, key, tempo and the description you typed.

The MY KITS page has three views:

- **SAVED:** every kit you kept, filed in a folder for its genre (Documents\Groove Grabber\Kits\Hip-Hop, \Rock, \Country...). Kits saved by older versions are moved into their genre folders automatically.
- **RECENT:** the last 48 kits you generated, saved or not, so a good one is never lost.
- **MY GROOVES:** the patterns you saved as your own on SAUCE (see SAUCE: how the drums go). Each shows a small picture of the pattern, its genre and style, tempo, swing, the pattern it started from and the kit it was saved with, with **OPEN** (show it on SAUCE to play, change or drag it, with its original kit or onto BUILD's current kit), **USE ON BUILD** (BUILD's preview and the export's Groove MIDI use it) and **DELETE** (click twice). The genre tabs and search work here too. **BACKUPS...** (top right) lists the copies kept before a groove was saved over, renamed or deleted; pick one to bring it back as a groove of its own.

**Finding a kit**

- **Genre tabs** under SAVED / RECENT: ALL, then one per genre you have kits in (TRAP, HIP-HOP, ROCK, COUNTRY...), each with its count. Click one to see only that genre.
- **Search** (top right): type any words from a kit's name, genre, style, decade, key or BPM, and every word must match. "g-funk 90", "westside", "A minor" and "92 bpm" all work, and the search combines with the genre tab. Press Esc to clear it.

Each kit shows its genre, style, decade, key, BPM, how many pads it fills and when it was made, with three buttons:

- **LOAD** opens it on the BUILD page, in place of the kit you have selected there.
- **EXPORT** exports it without loading it.
- **DELETE** (saved kits) or **SAVE** (recent kits).
- **TAKE ON TRIP** (saved kits, on your home computer with the cloud on): see Working away from home.

**OPEN KIT FILE...** opens a .ggkit file. Every export folder has one, so you can reopen any exported kit. A kit file points at your original sounds, so keep your drum folders where they are.

## Exporting to your DAW

**EXPORT** writes the kit as one WAV per pad, numbered in General MIDI order from note 36, already tuned, trimmed and level-matched. Drop them all on your drum sampler's first pad and every sound lands on the right note. Groove Agent, Drum Rack, FPC and the rest each take the files a little differently, so the export panel, Kit Info.txt and this page give the steps for your DAW.

**In the EXPORT panel**

- **Name:** the kit's name, which becomes the folder name. Change it if you like.
- **FOR:** the DAW the loading steps are written for. **Automatic** picks the DAW Groove Grabber is running in (Cubase, Live, FL Studio, Logic, Studio One, REAPER, Bitwig, Reason...). Pick one by hand in the app, or to get another DAW's steps. MPC sets 16-bit for you.
- **16-BIT / 24-BIT** and **44.1 kHz / 48 kHz.** Use 16-bit for MPCs and older samplers.
- **Song FX:** when the song has Song FX, the export puts them in a **Song FX** folder inside the kit's folder, numbered from Song FX 1 up to the last one used (a gap gets a silent file, so each lands on its own note). The kit's own files are exactly as without them. Drop the Song FX files on the pad for note 69 (A3 in Cubase) the same way: the export panel and Kit Info.txt give the step for your DAW.
- **MPC program (.pgm):** an MPC 1000 program with every pad and note set, for MPCs and samplers that import them. (Off for FL Studio: its file names are too long for an MPC program.)
- **Groove MIDI file:** the preview groove on the same notes, on MIDI channel 1 (your edited version if you edited it on SAUCE).
- **Silent files for empty pads:** keeps the numbering steady when a kit doesn't fill every pad. Leave it on.
- **In a genre folder:** puts the kit in a folder for its genre, for example Exports\Hip-Hop\90s Westside Classic. On by default.
- **CHANGE...** picks the export folder (default Documents\Groove Grabber\Exports). The "To:" line shows exactly where the kit will go. **EXPORT KIT** writes it, **SHOW FOLDER** opens it.
- After exporting, grab the **drag handle** and drop all the files on your sampler in one go. It's labelled for your DAW, for example **DRAG TO GROOVE AGENT - PAD C1** or **DRAG TO DRUM RACK - PAD C1**.

**What you get**

```
Exports/Hip-Hop/90s Westside Classic/
  01 Kick.wav  02 Rim.wav  03 Snare.wav ... 17 808.wav ... 22 FX 2.wav
  (23 sounds: ... 23 Kick 2.wav ... 27 FX 3.wav;  32 sounds: ... 33 FX 4.wav)
  90s Westside Classic.pgm          MPC 1000 program
  90s Westside Classic Groove.mid   the preview groove
  Kit Info.txt                      where every sound came from + the steps for your DAW
  90s Westside Classic.ggkit        reopen it in Groove Grabber
```

**For FL Studio, each file also carries the kit's name**, for example "01 Kick - 90s Westside Classic.wav". FPC finds its samples by file name, so this keeps two kits' kicks from ever getting mixed up.

**How many files:** a 17-sound kit exports 22 files (notes 36 to 57), a 23-sound kit 27 (36 to 62) and a 32-sound kit 33 (36 to 68). The export panel and Kit Info.txt count them for you, for example which of Groove Agent's pad groups the later files land in.

**Note names differ between DAWs.** The files always start on MIDI note 36, but DAWs name those notes differently: note 36 is C1 in Cubase, Live, Logic, Studio One and Bitwig, C2 in REAPER and C3 in FL Studio. The export panel, Kit Info.txt and the SAUCE grid use your DAW's names.

**Loading the kit, DAW by DAW**

{DAW_GUIDES}
**Or skip the sampler.** Groove Grabber is a drum instrument too: put it on an instrument track and it plays the kit you're editing on notes 36 to 57, the same layout as the export. It's the quickest way to sketch, and the only way in GarageBand.

**Other ways to use it**

- **The groove:** drop the Groove .mid on your drum track's lane (not below the last track, which makes a new track with no instrument).
- **Kit Info.txt** lists which pack every sound came from. Check each pack's licence before releasing music made with it.

## SAUCE: how the drums go

The SAUCE page explains how drums are played and programmed in a genre, style and decade, so you can build your own parts in your DAW. It opens on the genre, style and decade picked on BUILD, so it always starts with your song.

**THE RECIPE** (left)

- **Genre, decade and style** boxes: pick any other to read up on it. BUILD isn't changed.
- When you're on another style, **MATCH BUILD** goes back to your song's, and **USE ON BUILD** sets BUILD to this style and takes you there to generate kits.
- **At a glance:** the style's starting tempo, its low end (kick, or kick + 808), its usual percussion and the decades it's known for.
- **Build it in your DAW:** the five steps from pattern to finished part.

**THE PATTERN** (top)

- The style's grooves as a step grid: one row per drum, 16 steps a bar, two bars. The beats are steps 1, 5, 9 and 13, counted 1 e & a. Brighter cells are harder hits, faded ones are soft ghost notes, and split cells are rolls.
- Each row shows the note it plays in your DAW, for example "C1 (36)".
- The buttons across the top pick between the style's grooves.
- **BLANK** (the first button) is an empty two-bar pattern, to build your own from scratch. Its rows are the sounds of the kit you picked (KIT 01 to 04), all of them in a 23- or 32-sound kit, so you hear that kit as you click steps in. When there are more rows than fit, the pattern gets more of the page and the rows scroll (mouse wheel) under the count. It's kept with your song like any other change, SAVE AS MY GROOVE keeps it for every song, and BUILD's groove list has it as "Blank".
- **KIT 01 to 04** picks which of BUILD's four kits plays the pattern (the same as clicking that kit on BUILD). Point at one to see its name. One of MY GROOVES also has **ORIGINAL** here: the kit it was saved with (see My grooves below).
- **Play** (or the Space bar) plays it with the kit you picked. It plays at your song's tempo while you're on your song's style, and at the groove's own tempo when you're reading up on another.
- **The playhead moves where you click.** Click the count over the steps (1 e & a 2...) and the playhead jumps to that step and plays from there, even when it's stopped. Drag along the count to scrub. When you stop, the playhead stays where you last clicked, and Play and the Space bar start from there. Click "1" of bar 1 to start from the top again. (With Follow DAW on and your DAW playing, the DAW's position leads.)
- **DRAG MIDI** shows the tempo and swing it plays at, and drags the pattern into your DAW twice over (four bars for a two-bar groove), on the same notes as every Groove Grabber kit (MIDI channel 1). **Drop it on the lane of your drum track** (in Cubase, your Groove Agent SE or Groove Grabber track), at the bar where it should start. Dropped below the last track, most DAWs make a new track with no instrument on it, so it stays silent. The files are kept in Documents\Groove Grabber\Sauce MIDI.

**Editing the pattern**

- **Click a drum's name** (Kick, 808, Snare...) on the left of the grid to hear it from the kit you picked.
- **Drag a drum's name** into your DAW for **just that drum's MIDI**. Press the name and drag it out, the same way as DRAG MIDI. To drag several drums together, **Shift-click** their names (Ctrl-click works too; Cmd-click on a Mac). They light up. Then drag any one of the lit names. Shift-click a lit name again to turn it off. Dragging a name that isn't lit drags just that drum, even while others are lit. DRAG MIDI still drags the whole pattern. If you let go before you reach your DAW, nothing happens: just drag it again. The files go in Documents\Groove Grabber\Sauce MIDI, named for the drums in them ("... - Kick 86 BPM.mid", "... - Snare + Clap 86 BPM.mid").
  - **Why: a mixer channel for each part.** Make a track in your DAW with this kit and drop the kick's MIDI on it. Make another track with the same kit and drop the snare and clap there. Then put the hats, and the open hats, rims, percs and crashes, on tracks of their own. Each track has its own mixer channel, so you can EQ the kick and the 808 apart, duck the 808 when the kick hits, give the snare a short room reverb, and high-pass the hats, without touching the other parts. (In Cubase: add an Instrument track with Groove Agent SE, or Groove Grabber, for each part and load the same exported kit in each. Saving the first as a track preset makes the rest quick.)
- **Click a step** to add a hit or take one away. Hold the mouse down and drag along the row to do several. Each hit you add (or make harder, softer or a roll) plays as you click it.
- **Right-click** a hit to make it hard, medium or soft (a ghost note). Right-click an empty step for a soft ghost note.
- **Ctrl-click** (Alt-click on a Mac) a step for a roll: 2 quick hits in that step, Ctrl-click again for 3 (a triplet roll, the fast hi-hat flutter in trap and drill), and again for 1 hit. Right-click it afterwards to make the roll softer.
- **+ ADD DRUM** adds a row for a drum the pattern doesn't use yet (rim, toms, ride, percussion, FX...).
- **Right-click a drum's name** for **Hear it**, **Move its hits to...** (every hit on that row moves onto another drum of the kit, say FX 4's onto FX 1; a step the other drum already has stays one hit) and **Clear this row**. UNDO takes either back. A row the kit hasn't got a sound for says what plays it instead ("plays FX 2") or "no sound", in place of its note.
- **– and +** beside "2 BARS" (top left of the grid) make the pattern shorter or longer, from 1 to 4 bars. A new bar carries the pattern on from its start, so a 2-bar groove A B becomes A B A, then A B A B; change the last bar into a fill from there. – takes the last bar off. UNDO takes either back.
- **HALF SPEED** (lit while it's on) plays every step as an 8th note instead of a 16th, so the pattern plays at half speed at your tempo: 2 bars of steps take 4 bars, 4 take 8. Use it for a beat written on a half-time grid, where each box is an 8th (many drum apps and chord apps show half-time beats that way): type it in box for box at your song's real tempo. The count over the steps reads 1 & 2 & instead of 1 e & a, and the bar lines fall every 8 steps. The steps don't move; SAUCE, DRAG MIDI, BUILD's preview and the export all play it at half speed. It's saved with the pattern (in your song, and by SAVE AS MY GROOVE and SAVE); click it again to turn it off, or UNDO. Unlike HALF TIME, nothing is spread out or kept at pace: the whole beat, hats too, plays half as fast.
- **HALF TIME** turns the pattern into its half-time version: the kick, snare and the rest spread over twice the length (the snare moves from 2 and 4 to 3), so 1 bar becomes 2 and 2 become 4. **DOUBLE TIME** plays them twice as fast and twice over, so the pattern keeps its number of bars. The hats and ride keep their pace in both, the way drummers play it. Quick 16ths squeezed by DOUBLE TIME become a step's quick double. HALF TIME works on 1- and 2-bar patterns (a longer one would pass 4 bars: to hear a longer one in half time, use BUILD's OPTIONS > TIME). UNDO takes either back.
- **SWING** (under the grid) sets the pattern's swing, from 50% (straight) to 66% (a full triplet). Double-click it for straight. It's saved with the pattern like your other changes (UNDO takes it back), and DRAG MIDI and BUILD's preview play it that way.
- **UNDO** takes back your last change. **RESET** goes back to the original pattern (and UNDO brings your version back).
- An edited pattern shows **EDITED**. Your version is saved with your song (in your DAW project), plays while you edit, and is also what BUILD's preview groove plays and what goes into the export's Groove MIDI file. The groove list on BUILD marks it "edited".

**My grooves: patterns you keep for every song**

An edit belongs to one song. To keep a pattern for all your songs, save it as your own:

1. Shape the pattern (or take a style's pattern as it is) and press **SAVE AS MY GROOVE**.
2. Type a name ("Late Snare Bounce"), then:
    - **SAVE** (or Enter) keeps your version under its new name. The pattern you started from goes back to its original, so BUILD's groove list still has the original under its own name. (UNDO on the original brings your changes back.)
    - **SAVE & REPLACE ON BUILD** does the same, and BUILD's preview plays your version in place of the original (and the export's Groove MIDI uses it).
    - **CANCEL** (or Esc) leaves it.
3. It's saved on your computer in Documents\Groove Grabber\My Grooves, with its tempo and swing and the kit you heard it with, and listed under MY GROOVES here and on the MY KITS page.

- **MY GROOVES** (next to the pattern buttons) lists your grooves, this genre's first and the rest under Other genres. Point at one to choose how it loads:
    - **With its original kit**: the kit you made it with, sound for sound. It plays on SAUCE only. BUILD's four kits, and the one picked there, stay exactly as they are, and BUILD keeps playing its own kit. Clicking the groove's name loads it this way.
    - **Onto BUILD's current kit**: your hits on the kit picked on BUILD, to hear the beat with your new sounds.
- While it shows, the KIT row has **ORIGINAL** beside 01 to 04, so you can switch between its original kit and BUILD's kits any time. Going to another pattern goes back to BUILD's kit.
- While SAUCE plays the original kit, its drum names and the notes from your DAW play that kit too. On the other pages, BUILD's kit plays.
- Which kit a groove keeps: the one playing when you saved it (SAVE AS MY GROOVE, SAVE AS COPY, or a MIDI file dropped on SAUCE). SAVE keeps its original kit. A groove saved before Groove Grabber 1.0.29 has no original kit yet; SAVE it once and it keeps the kit you hear it with.
- The kit points at your sound files: if you move or delete them, those sounds are silent in the original kit.
- While one of your grooves is showing, it's marked **MY GROOVE**. **Nothing changes it until you say so**: as soon as you change a step it's marked **CHANGED**, and then:
    - **SAVE** puts your changes into this groove.
    - **SAVE AS COPY** saves your changes as a new groove (the name counts up: "Trap 1" becomes "Trap 2"), and this one stays exactly as it was saved. SAVE AS COPY works without changes too, for a copy to experiment on.
    - **REVERT** drops the changes (UNDO brings them back).
    - Changes you haven't saved stay with the song, so they're still there when you reopen the project.
- **RENAME** gives it a new name and changes nothing else. **DELETE** removes it (click it twice: the first click asks SURE?).
- **A copy is always kept.** Before a groove is saved over, renamed or deleted, a copy goes to Documents\Groove Grabber\My Grooves\Backups. MY KITS > MY GROOVES > **BACKUPS...** brings any of them back.
- BUILD's groove list has a **MY GROOVES** section in every song: pick one to hear new kits in your groove, and it's what goes into the export's Groove MIDI file. If you delete it, BUILD goes back to the style's own groove.

**Drop a MIDI pattern on SAUCE**

Drag a MIDI file (.mid) onto the SAUCE page: a drum part from Song Savant, a clip from your DAW, or a file from a folder. It becomes one of **MY GROOVES**, named after the file, saved with the genre and style you're on, and shows on the grid to play, change and save.

- Each note goes to its drum. Files from Song Savant and Groove Grabber say which drum layout they use, so the 808 and the percussion land on their own rows. Other files are read as the usual General MIDI drums (what most DAWs and drum maps use).
- It starts from the first bar with a note, and keeps up to **4 bars**. A pattern that plays the same two bars twice (what DRAG MIDI gives) comes back as those two bars.
- The hits are lined up to the grid's 16ths. Two or three quick hits in one step stay a roll. If the pattern swings, Groove Grabber finds its swing and sets SWING to match.
- The tempo comes from the file (or your song's tempo when the file has none).
- Notes that aren't drums (a bass line, say) are left out. The message at the bottom says what came in.
- A drag you start on SAUCE (DRAG MIDI or a drum's name) that you let go over Groove Grabber itself does nothing: nothing is added and the pattern stays as it is. Drag it again and drop it on your DAW's track.

**Coach my beat: feedback on your pattern**

**COACH MY BEAT** (top right of the bottom panel) looks at a pattern you changed, BLANK, or one of MY GROOVES (a beat you dropped in from your DAW too), next to the genre, style and decade picked on the left and your song's tempo.

- **Four ratings:** Groove fit (backbeat, kick, hats, low end), Feel (swing, accents, ghost notes, tempo), Space (crowded steps, a busy kick or hats) and Variation (does the last bar move).
- **What to work on:** up to six tips, the biggest first. Each is a direct line in bold, then why the style does it. Point at a tip and its steps light up on the grid.
- **TRY IT** makes the change for you (UNDO takes it back) and the coach looks again.
- **ON PURPOSE** leaves a tip out for this pattern, when you did it that way on purpose, and it stays out after you close Groove Grabber: for one of MY GROOVES in every song, for any other pattern with the song (your DAW project). **BRING THEM BACK** shows them again.
- **What's working:** what you got right.
- The coach compares your beat with the style's own grooves and its SAUCE table. It only suggests adding something when every one of the style's grooves has it, and taking something out when none of them do, so its tips are about the style, not one way of playing it. It reads the pattern, not the sounds.
- Change the beat or the style and the report says so: press **COACH AGAIN**. **THE SAUCE** goes back to the write-up.

**THE SAUCE** (bottom)

- **The pocket:** what makes this style feel like itself, with its tempo, swing, time feel and low end.
- **Kick, Snare and clap, Hats and cymbals, Percussion and toms, 808 and bass:** where each one goes and how it moves.
- **Fills and changes:** what changes between verse, hook, bridge and drop.
- **Sauce tips:** velocity, ghost notes, timing, layering and mix moves.
- With a decade picked, **In the 90s** (or whichever) adds how that genre's drums sounded then, the gear of the time and how to get that sound in your DAW.

Swing is given MPC-style: 50% is straight, about 54 to 58% light, 60 to 62% heavy and 66% a full triplet. The DRAG MIDI handle shows the swing the pattern plays at (for example "4 bars, 92 BPM, swing 60%"), and BUILD's swing slider covers the same range and shows its value the same way when you point at it. Swing stops at a full triplet: past that the late note lands nearer the next one than its own beat, and it sounds lopsided rather than swung. DAWs name their swing controls differently, so match the feel rather than the number.

## FX: your effects

The FX page gathers every effect in your library (anything LIBRARY lists as FX) and sorts it by kind:

| Group | Kinds |
| --- | --- |
| Build-ups | Riser, reverse cymbal, swell (a reversed snare or hit) |
| Hits | Impact, sub drop / boom |
| Falls and moves | Downlifter, sweep, whoosh, tape stop, rewind |
| Textures | Vinyl crackle, noise bed |
| Accents | Scratch, zap, laser, blip, glitch, air horn / siren |

- **How it knows the kind.** A file's name and folders come first ("Riser 4 Bars", "Tape Stop", "Transitions/Reverse Crash"). With no name to go by ("FX 01", "Untitled"), it listens to the whole sound: where it's loudest, whether it gets brighter or darker, whether its pitch rises, falls or wobbles, how steady and how noisy it is. The first time, it takes a moment to sort them (it says "sorting your effects..."); after that it remembers. Each effect says whether its kind came from its name, its sound, or you.
- **Wrong kind?** Right-click it and pick "It's really a...". What you set is never changed again (marked with a star).
- **Kinds** (left): click one to see only those; the number is how many you have. "Every effect" shows them all.
- **The list**: name, kind, length, its length in **bars at your song's tempo** (a riser of exactly 2 bars starts 2 bars before the change), its note when it holds one, how well it **fits** your song (BUILD's genre and decade: Great fit, Fits or Unusual), and its pack. Click a column to sort, search by name, pack or kind, and press **FITS MY SONG FIRST** to put the best fits at the top.
- **Click an effect** to hear it (the arrow keys move through the list and play each one; Space plays the one picked).
- **The effect** (right): its sound, length, note, where it goes against the beat, its fit for your song and where it's at home ("Best in: EDM / Dance, Pop, Trap... 2000s to today"), and a tip on how it's used. The fit is only advice: use anything you like.
- **HEAR IT IN TIME** plays it over BUILD's groove and kit, at your tempo, placed where it belongs: a build-up (riser, reverse cymbal, swell, sweep, tape stop, rewind) **ends** on a downbeat, a hit or an accent **starts** on one, a whoosh **peaks** on one, a texture runs from the downbeat. One bar of the groove plays first and two after. With no kits yet it plays over a click. Press it again (STOP) to stop.
- **FIT** (AS IT IS, 1 BAR, 2, 4, 8) makes the effect that many bars long at your song's tempo, lined up the way it's used: a build-up (riser, reverse cymbal, swell, sweep, tape stop, rewind) **ends** right on the bar line, a whoosh **peaks** on it, and a hit, fall, texture or accent **starts** on it. Too long, it's trimmed from its start (a riser keeps its climb to the top); too short, it's stretched without changing its pitch (up to 4 times its length; past that, silence fills the rest). Hits and accents (an impact, a scratch, a laser) are never stretched: they start on the downbeat and ring as they are. The panel says what FIT does to it ("2 bars: trimmed from its start", "4 bars: stretched x1.6, pitch kept"). HEAR IT IN TIME, DRAG, ADD TO SONG FX and PUT ON THIS KIT all use it, so a 2-bar riser on a pad starts exactly 2 bars before the change. AS IT IS leaves it its own length. FIT goes by the BPM in the header (your song's tempo), and the pads fit again when you change it. In a DAW, set it to your project's tempo (IMPORT SONG > Use my DAW's tempo): the panel says so when your DAW plays at a different one ("Tempo: your DAW is at 140 BPM").
- **Tuned to your key.** With a KEY set and "Tune kick, 808, toms, FX to key" on (BUILD > OPTIONS), an effect that holds a clear, steady note is tuned to the key: a boom or an impact with a tone to the key's root (like the 808), a zap, blip, horn or other accent to the nearest note of the scale. The panel says so ("Key: tuned -1.0 st to A Minor", or "in A Minor already"). Noise effects (risers, crackle, whooshes) and effects whose pitch slides (lasers, tape stops) are left alone. The pads, HEAR IT IN TIME and DRAG play it tuned, and changing the key tunes it again.
- **DRAG** the effect onto an audio track in your DAW. As it is (no FIT, nothing to tune), it's the original file. With a FIT or a tuning, it's a new file made just like the pad plays it, named with what was done ("Riser 4 Bars (2 bars at 90 BPM).wav", "Air Horn (-1.0 st to Am).wav") and kept in Documents/Groove Grabber/FX Renders. Put a fit build-up's end on the bar line where the change comes (or its start 2 bars before it, for a 2-bar FIT).
- **ADD TO SONG FX** puts it on the next free **Song FX** pad: every kit plays it (notes 69 and up), it shows on BUILD's SONG FX row and as a row on SAUCE's grid, and it goes out with every export. When they're all taken, it asks which one to replace. When the effect is already there, the button reads **REMOVE FROM SONG FX**.
- **PUT ON THIS KIT** puts it on one of the kit's own FX pads instead (FX 1 and 2, up to FX 4 in a 32-sound kit): that kit only. When they're full, it asks which one to replace.
- Both take the FIT you picked with them. To change it later, click the pad on BUILD and use **FIT** in the pad editor.
- **In your song** (under the effect's length) says where it is now: on a Song FX pad, or on a kit's own FX pad.

## IMPORT SONG: bring in your song

Click **IMPORT SONG** in the header and pick **Song file...**, or drop the file on IMPORT SONG or on the YOUR SONG panel.

| What you import | What it brings |
| --- | --- |
| A bounce or rough mix (WAV, AIFF, FLAC, MP3, OGG) | Its tempo and key, worked out from the audio (it takes a few seconds). A tempo heard in audio can be double or half the one you count, so you pick (88 or 176). When it isn't sure of the key, it says "a guess". |
| A MIDI file exported from your DAW (.mid) | Its tempo, and its key: from its key signature, or worked out from the notes. (A plain C major signature is often just the DAW's default, so then the notes decide.) Its drum part too (channel 10, or a track named Drums or after a drum plug-in), to keep as one of MY GROOVES. |
| A Song Savant song (.sssong) | Everything: its description, genre, style, decade, key and tempo, and four kits built for it. |
| A Key Compass song (.kcsong) | Its key (or the key of its chords) and its tempo. |

**Nothing changes until you say so.** What it found shows under your description ("Late Night.wav": A Minor, 92 BPM), with:

- **USE IT**: sets the key and tempo. Your kits are retuned to the key; GENERATE KITS makes new ones. For a Song Savant song it's **USE IT AND BUILD**: it sets everything and builds four kits.
- **88 / 176** (a bounce): the tempo to use.
- **DRUMS TO MY GROOVES** (a MIDI file with drums): keeps its drum part as one of MY GROOVES (its busiest 4 bars, not an intro's lone crash), with the genre and style picked on BUILD. Open it on SAUCE to play, change or drag it. Drums in 3/4 or 6/8 aren't offered, because SAUCE's grooves are in 4/4.
- **X**: nothing changes.

The rest of the menu:

- **Use my DAW's tempo (140 BPM)**: in the plug-in, once your DAW has played, sets BPM to your project's tempo. DAWs don't tell plug-ins the key.
- **From Song Savant** and **From Key Compass** list their recent songs, when those apps' songs are on this computer. Picking one uses it at once (the menu already shows its key and tempo). **Choose the Key Compass songs folder...** if yours live somewhere other than the default; importing a Key Compass song by its file remembers its folder too.

A DAW's project file (Cubase .cpr and the like) can't be read: export a mixdown or a MIDI file from your DAW and import that. With a key set and "Tune kick, 808, toms, FX to key" on, the kits are tuned to your song.

## Working away from home

Make beats on your laptop with the kits you'd build at home. The cloud keeps your saved kits and My Grooves on both computers, and on the laptop BUILD picks kits from the sounds you have at home, so a kit you make on the trip is made of your real samples when you're back. It's your own cloud (the Grabber Audio Cloud, on your Cloudflare account): nobody else's server sees your kits. Nothing about it happens until you turn it on.

**Setting it up (once)**

1. On your **home computer** (the one with your samples), click the **cloud** in the header, then **THIS IS MY HOME COMPUTER: TURN IT ON**. It sends what the LIBRARY measured about each of your sounds (never the sounds themselves) and gives you a code.
2. Click **SHOW MY CODE** and write the code down. Keep it to yourself: it works like a password.
3. On your **laptop**, click the cloud, then **THIS IS MY LAPTOP: I HAVE A CODE**, type the code and click **JOIN**.

That's it. Your other Grabber Audio apps (Song Savant...) use the same code on that computer, so you only type it once. The kits and My Grooves you saved before turning the cloud on go up as soon as it starts.

**Every day**

- **Save a kit** (the heart or SAVE KIT) on either computer and it's in MY KITS on the other one too, the next time it's online. Deletes go across as well. My Grooves and the coach's ON PURPOSE marks travel the same way. Edits on SAUCE that you haven't saved stay with the song, as always.
- **On the laptop, GENERATE KITS picks from your home computer's sounds**, the same way it would at home. A kit made this way says "picked away from home" in MY KITS and in its Kit Info.
- **What you hear on the laptop:** a sound that's on the laptop too (or on your sample drive, plugged in) plays as itself. A sound that's only at home plays a **stand-in**, a sound made to match what was measured (a kick on its note, a snare as bright and as long), so you can still write the beat. A kit with stand-ins is marked **SKETCH** in MY KITS. Back home, the same kit plays your real samples.
- **TAKE ON TRIP** (MY KITS, on your home computer): puts a saved kit's real sounds in the cloud (each up to 8 seconds), so the laptop plays them exactly, without the drive. The kit shows **ON THE TRIP** and **PACKED**; click again to take them off. Change the kit's sounds and they're packed again.
- **No internet?** Everything keeps working. Changes wait on the computer and go up when it's back online. **SYNC NOW** (in the cloud panel) checks straight away and then says how it went: "Synced just now" with how many kits and My Grooves are in the cloud and on this computer, or what's wrong in plain words (no internet, a code the cloud doesn't know, the cloud full...). The panel always shows those counts, so you can see at a glance whether both computers have everything.
- **The code doesn't match?** If the panel says the cloud doesn't know this computer's code, click SHOW MY CODE on both computers and compare. If they differ, TURN OFF HERE on the laptop and join again with the home computer's code.
- **A kit or groove changed on both computers** before they caught up: the cloud in the header turns amber and the cloud panel asks which one you want. **KEEP THIS COMPUTER'S**, **KEEP THE OTHER ONE**, or **KEEP BOTH** (yours becomes "Name (this computer's name)"). Nothing is lost: the one you don't keep is backed up (kits in Kit Backups, grooves in My Grooves' BACKUPS...).
- Before the cloud brings a newer copy of a kit or a groove, the old one is backed up the same way.

**Other buttons in the cloud panel**

- **MAKE THIS MY LAPTOP / MAKE THIS MY HOME COMPUTER** swaps what this computer is (for when you move your samples to another computer).
- **TURN OFF HERE** (click twice) stops the cloud on this computer. Your kits and grooves stay where they are.

**Your samples on a portable drive**

If your samples are on a portable drive (an SD card or a USB drive), Groove Grabber remembers your folders and your kits' sounds by the drive, not by its letter. Plug it into the laptop as E: when it was D: at home, and your folders and kits still find their sounds. A folder on a drive that isn't plugged in says so in the LIBRARY: its sounds are kept for when it is, never forgotten by a scan.

## Working with Song Savant and Sample Snagger

**Song Savant**

Song Savant suggests the sounds for a whole song from the instruments you own. On its drum card, **SEND TO GROOVE GRABBER** passes the song over: its description, genre, style, decade, key and tempo (and the sections of its arrangement).

- If Groove Grabber is open, the BUILD page shows **Song Savant sent "..."** under your description for a day, with **USE IT AND BUILD**. Click it and Groove Grabber sets everything and builds four kits for the song, tuned to its key. The **X** next to it hides it. If you change the song in Song Savant and send it again, the newer send takes the place of the one shown, so its tempo and key are the ones used.
- Every song Song Savant sent is also in the **IMPORT SONG** menu, under FROM SONG SAVANT. Picking one does the same.
- Click **SAVE KIT** on the kit you like. If Song Savant is open, that kit lands on its drum card by itself within a few seconds, locked, and Song Savant's starter drum parts and arrangement use it (Song Savant 0.10.1 or newer). Every other kit you save shows up among Song Savant's drum choices.
- In your DAW, put Groove Grabber on an instrument track, open **MY KITS** and **LOAD** the kit, then drag Song Savant's drum part onto that track: it plays Groove Grabber's pads, and in 808 styles the 808 plays with the kick.

- **Drum patterns go both ways** (Song Savant 1.3.0 or newer). Drag DRAG MIDI from SAUCE onto Song Savant (its drum card, a drums box on its ARRANGE page, or its drum piano roll), and each drum lands on its own row, the 808 too. Drag Song Savant's drum part (its piano roll's drag tag, or a drums box on ARRANGE) onto SAUCE, and it becomes one of MY GROOVES (see Drop a MIDI pattern on SAUCE). If one of them is the plug-in in your DAW, drag the pattern into the DAW first, then from the DAW onto the other.

The songs are small files in Documents\Song Savant\Songs.

**Sample Snagger**

Your Sample Snagger library (Documents\Sample Snagger\Samples) is added to the LIBRARY automatically and scanned like any other folder.

- **One-shot snags** (a single kick, snare, clap...) become kit sounds straight away.
- **Longer snags** count as loops and are left out of kits. To use their drums, put them through HARVEST HITS.

**Getting the drums from a specific song**

1. In Sample Snagger, snag a spot where the drums are exposed: an intro, a breakdown or a drum break. Vocals, bass or music on top come along with every hit.
2. On the LIBRARY page, drag the snag onto **HARVEST HITS**. Every hit is cut out and the cleanest soft, medium and hard version of each is filed under Harvested.
3. On the BUILD page, under **USE SOUNDS FROM**, switch off everything except Harvested to build only from that song's hits, or leave the others on to mix them with your packs.
4. Click **IMPORT SONG**, pick **Song file...** and the same song (or drop it on YOUR SONG), then **USE IT** to match its key and BPM.
5. Generate.

If you release a track that uses drums lifted from someone else's record, that sample needs clearing.

## Reference: styles, decades and names

**Styles.** Every genre has a General style plus the styles below. Type any of the words in the middle column, or pick the style from the drop-down. Each style has four kit directions, its own preview grooves and a starting tempo.

| Genre | Style | Type words like | Tempo (BPM) |
| --- | --- | --- | --- |
| Hip-Hop | East Coast / Boom Bap | boom bap, east coast, golden era, jazz rap | 92 |
| Hip-Hop | West Coast / G-Funk | g-funk, west coast, lowrider, talkbox | 94 |
| Hip-Hop | Memphis / Phonk | memphis, phonk, drift phonk, cowbell phonk | 136 |
| Hip-Hop | Southern / Crunk | crunk, dirty south, southern rap, chopped and screwed | 78 |
| Hip-Hop | Old School / Electro | old school, electro rap, electro funk, breakdance | 108 |
| Trap | Atlanta Trap | atlanta, atl, street trap, hard trap | 140 |
| Trap | UK Drill | uk drill, london drill, road rap | 142 |
| Trap | NY Drill | ny drill, brooklyn drill, bronx drill, sample drill | 142 |
| Trap | Rage / Hyper | rage, hyper trap, distorted trap, opium | 155 |
| Trap | Plugg / Melodic | plugg, pluggnb, melodic trap, emo rap | 150 |
| R&B | 90s R&B / New Jack | new jack swing, slow jam, quiet storm | 100 |
| R&B | Neo Soul | neo soul, nu soul | 82 |
| R&B | Modern / Alt R&B | alt r&b, trap soul, dark r&b | 70 |
| R&B | Funk / Motown | motown, funk, p-funk, classic soul | 108 |
| Pop | Synth Pop / 80s | synth pop, synthwave, new wave, retrowave | 118 |
| Pop | Dance Pop | dance pop, club pop, disco pop, electropop | 124 |
| Pop | Pop Rock | pop rock, power pop, arena pop | 128 |
| Pop | Indie / Bedroom Pop | indie pop, bedroom pop, dream pop, chill pop | 100 |
| Rock | Classic Rock | classic rock, blues rock, southern rock, psych rock | 116 |
| Rock | Hard Rock | hard rock, arena rock, stadium rock, hair metal | 124 |
| Rock | Metal | metal, heavy metal, metalcore, thrash, djent, nu metal | 150 |
| Rock | Alt / Grunge | grunge, alternative, alt rock, indie rock, post punk | 112 |
| Rock | Punk / Pop Punk | punk, pop punk, skate punk, emo | 172 |
| Country | Classic / Honky Tonk | honky tonk, outlaw, classic country, train beat | 108 |
| Country | Modern Nashville | modern country, country pop, nashville, bro country | 116 |
| Country | Country Rap / Trap | country rap, country trap, hick hop | 140 |
| Country | Americana / Folk | americana, folk, bluegrass, roots, stomp and clap | 96 |
| Worship | Modern Worship | modern worship, ccm, contemporary christian | 72 |
| Worship | Gospel / Church | gospel, church, gospel chops, shout music | 100 |
| Worship | Ambient / Hymns | ambient worship, prayer, soaking, hymns | 68 |
| EDM | House | house, deep house, tech house, uk garage | 124 |
| EDM | Techno | techno, industrial, warehouse, detroit techno | 132 |
| EDM | Drum & Bass | drum and bass, dnb, jungle, liquid dnb | 174 |
| EDM | Dubstep / Bass | dubstep, riddim, bass music | 140 |
| EDM | Disco / Nu-Disco | disco, nu disco, italo, boogie | 120 |
| Lo-Fi | Jazz Hop / Chillhop | jazz hop, chillhop, lofi hip hop, study beats | 85 |
| Lo-Fi | Lo-Fi Trap / Sad | lofi trap, sad trap, sad beat | 75 |
| Cinematic | Epic Trailer | trailer, epic trailer, action movie, blockbuster | 100 |
| Cinematic | Dark / Horror | horror, thriller, suspense | 90 |
| Cinematic | World Percussion | world percussion, tribal, taiko, hand drums | 100 |

**Decades.** A decade moves all four kits toward its sound. With a genre and no named style, it also picks the style that decade is known for.

| Decade | Sound | With just a genre, it picks |
| --- | --- | --- |
| 60s | Warm, roomy, all live | R&B: Funk / Motown. Rock: Classic. Country: Classic. |
| 70s | Dry, deadened, warm | R&B: Funk / Motown. Rock: Classic. Country: Classic. EDM: Disco. |
| 80s | Gated rooms, drum machines | Hip-Hop: Old School. Pop: Synth Pop. Rock: Hard Rock. Country: Classic. EDM: Disco. |
| 90s | Samplers, punchy and warm | Hip-Hop: East Coast. R&B: New Jack. Rock: Alt / Grunge. Country: Classic. EDM: House. |
| 2000s | Tighter, louder, cleaner | Hip-Hop: Southern / Crunk. R&B: Neo Soul. Pop: Dance Pop. Rock: Punk. |
| 2010s | Crisp and clean | Trap: Atlanta. R&B: Alt R&B. Pop: Dance Pop. Country: Modern Nashville. Worship: Modern. EDM: Dubstep. |
| Today | Modern, polished, hard | Trap: Atlanta. R&B: Alt R&B. Pop: Indie. Country: Modern Nashville. Worship: Modern. EDM: Techno. |

**Artists and songs.** A sample of the names built in, by the genre they belong to. Many artists also have a take in other genres.

| Genre | Some of the names it knows |
| --- | --- |
| Hip-Hop | Dr. Dre, Snoop Dogg, Warren G, 2Pac, Ice Cube, Nas, Biggie, Wu-Tang, DJ Premier, J Dilla, Kendrick Lamar, OutKast, Three 6 Mafia, Run-DMC, Eminem, Kanye West |
| Trap | Metro Boomin, Future, Migos, 21 Savage, Lil Baby, Travis Scott, Playboi Carti, Pop Smoke, Central Cee, Lecrae |
| R&B | Teddy Riley, TLC, Aaliyah, D'Angelo, Erykah Badu, The Weeknd, Bryson Tiller, SZA, Bruno Mars, Stevie Wonder, James Brown, Prince |
| Pop | Michael Jackson, Phil Collins, Madonna, Dua Lipa, Taylor Swift, Ed Sheeran, Billie Eilish, Post Malone, Bon Jovi, Coldplay |
| Rock | Led Zeppelin, The Beatles, AC/DC, Def Leppard, Foo Fighters, Metallica, Linkin Park, Nirvana, Red Hot Chili Peppers, Green Day, blink-182 |
| Country | Johnny Cash, Willie Nelson, George Strait, Garth Brooks, Luke Bryan, Morgan Wallen, Luke Combs, Chris Stapleton, Zach Bryan, Jelly Roll, Lil Nas X |
| Worship | Hillsong, Elevation Worship, Bethel Music, Maverick City Music, Chris Tomlin, Kirk Franklin, CeCe Winans, Tasha Cobbs Leonard |
| EDM | Daft Punk, Avicii, Calvin Harris, Skrillex, Illenium, Pendulum, Bee Gees, Giorgio Moroder |
| Lo-Fi / Cinematic | Nujabes, Lofi Girl, Joji, Hans Zimmer, John Williams, John Carpenter |

Songs work the same way, for example "Still D.R.E.", "Regulate", "N.Y. State of Mind", "Mask Off", "In the Air Tonight", "Billie Jean", "Livin' on a Prayer", "When the Levee Breaks", "Folsom Prison Blues", "Old Town Road", "Way Maker" and "Uptown Funk".

## Tips and troubleshooting

| If... | Try this |
| --- | --- |
| A sound has the wrong type (a tom filed as an 808) | LIBRARY: right-click it, **It's really a...** and pick the right type. The fix sticks. |
| One sound keeps turning up and you don't like it | Right-click it, **Never use this sound**. Use **Favourite** on sounds you want more often. |
| A vocal chop or melody slipped into a kit | Right-click it in LIBRARY, **It's really a... Vocal / Melodic**. It won't be used again. |
| "No kicks / snares / hats in your library yet" | Add a pack that has them, or check that its folder is switched on and its kind is ticked under USE SOUNDS FROM. |
| The four kits feel too alike | Use the dice (Surprise me), move the sliders further, or name a style or artist. |
| A word or artist you typed didn't change anything | Check the blue "understood" line under the box. Use the drop-downs, or give a common-word name a cue ("like Future"). |
| Pads sound out of tune with your song | Set the right KEY in the header, or switch off "Tune kick, 808, toms, FX to key". Fine-tune with the pad's TUNE knob. |
| The plug-in doesn't show up in your DAW | It's an instrument: look in your instrument list (Cubase: under Drum, by Grabber Audio). On Windows the VST3 is in C:\Program Files\Common Files\VST3. In Cubase, if it was ever blocked, open Studio > VST Plug-in Manager, show the blocklist, select Groove Grabber and click Reactivate. |
| No sound from the standalone app | Gear menu, **Audio / MIDI settings...**, and pick your output device. |
| Your DAW froze while closing a project or quitting | Fixed in 1.0.13 (Cubase could freeze when it quit). If it ever happens again, send Documents\Groove Grabber\Groove Grabber log.txt: its last lines show how far closing got. |
| The groove drifts from your song | Turn on **Follow DAW** in the groove bar. |
| Sounds land on the wrong pads in your sampler | Keep "Silent files for empty pads" on, and drop all 22 files on the note 36 pad. In Groove Agent, drop on the lowest drop icon; in Studio One, hold Shift. See Exporting to your DAW. |
| All the files stacked up on one pad | The sampler layered them. Drop them again the way your DAW spreads them (Exporting to your DAW), or one file per pad in FPC, REAPER and Kong. |
| Note names in the steps don't match your DAW | Pick your DAW under FOR in the export panel. The notes are the same; only the names differ (note 36 is C1 in Cubase, C3 in FL Studio). |
| Open hats ring over closed hats | Put the Closed Hat, Pedal Hat and Open Hat pads (notes 42, 44 and 46) in the same choke / exclusive group. |
| A pattern you dragged in from SAUCE doesn't play | It was dropped on empty space, so your DAW made a new track with no instrument. Drag the part onto your drum track (Groove Agent, Groove Grabber...), or set that track's output to your drum instrument. Next time, drop it straight on the drum track's lane. |
| You changed a pattern on SAUCE and want the original back | Press RESET under the pattern. UNDO brings your version back. |
| You want to hear one part of a pattern again and again | Click the count over the steps where it starts: it plays from there. Play and Space start from that spot until you click somewhere else. |
| You want feedback on a beat you made | SAUCE: change a pattern (or build one from BLANK, or drop your MIDI on SAUCE), pick the style it's for, and press COACH MY BEAT. |
| You want to build a pattern from scratch | SAUCE: press **BLANK**, pick the kit with KIT 01 to 04, click the steps in and set SWING. SAVE AS MY GROOVE keeps it for every song. |
| You want a riser or an impact on every kit | FX: pick it and press ADD TO SONG FX. It's on every kit's Song FX pads (notes 69 up), kept when you generate again, and exported in the kit's Song FX folder. |
| BUILD says "+4 waiting" under SONG FX | Your song has more Song FX than this KIT SIZE has pads (4 for 17 sounds, 6 for 23, 8 for 32). They're kept: a bigger KIT SIZE plays them. |
| An effect isn't on the FX page | LIBRARY files it as something else (a loop, a perc...). Right-click it there and pick "It's really a..." > FX. |
| The imported song's tempo is double (or half) what you count | On the strip under the description, pick the other tempo (88 / 176) before USE IT, or type it in BPM. |
| Your DAW's project file won't import | Groove Grabber can't read project files. Export a mixdown or a MIDI file from your DAW and import that. |
| Cubase adds an empty "SysEx Data" track each time you drag a pattern in | Patterns from Groove Grabber before 1.0.39 were a kind of MIDI file (format 0) that Cubase splits up, giving the tempo and the pattern's name a track of their own. Delete those tracks: they hold no notes, so nothing changes. Patterns dragged from 1.0.39 on don't do it. For older MIDI files: Preferences > MIDI > MIDI File, untick **Auto Dissolve Format 0**. |
| A pattern dragged into your DAW plays nothing on your exported kit | The kit's files landed on the wrong pads. Groove Grabber's patterns put the kick on C1 (note 36), the snare on D1 and so on, so **01 Kick** must sit on C1. In Groove Agent, drop the files on the C1 pad (pad group 3), on the lowest drop icon; if 01 Kick shows on another note (E3, say), clear the pads and drop again on C1. The export panel's steps for your DAW end with this check. |
| A pattern made on a bigger kit has rows that sound different (or silent) on a smaller kit | A second sound the smaller kit hasn't got plays its first: the row says "plays Clap", "plays FX 2". To use another drum instead, right-click the row's name on SAUCE and pick Move its hits to... "no sound" means the kit left that pad empty (PERC, FX or LOW END under BUILD > OPTIONS). |
| You want a 3- or 4-bar loop on SAUCE | Click + beside "2 BARS" over the grid: each new bar repeats the pattern from its start. Then change the last bar into a fill. |
| A beat copied box for box from another app plays twice as fast at your song's tempo | That app's grid is half time: each box is an 8th. Turn on HALF SPEED on SAUCE (under the grid): every step plays as an 8th, at your tempo. |
| You want the beat half time (or double time) | On SAUCE, HALF TIME or DOUBLE TIME changes the pattern itself (UNDO takes it back). On BUILD, OPTIONS > TIME plays and exports any groove that way and leaves the pattern alone. |
| You want a song's drums as a SAUCE pattern | Export the song (or just its drums) as a MIDI file, IMPORT SONG, then DRUMS TO MY GROOVES. |
| You want to hear where a riser should start | FX: pick it and press HEAR IT IN TIME. It ends on the downbeat, and the BARS column says how long it runs at your tempo. |
| You want a riser exactly 2 (or 4) bars long | FX: pick it, set FIT to 2, then DRAG it, ADD TO SONG FX or PUT ON THIS KIT. It ends right on the bar line, trimmed or stretched (its pitch kept). On a pad already: click the pad on BUILD and use FIT in the pad editor. |
| An effect sounds out of key | Set the KEY and switch on "Tune kick, 808, toms, FX to key": effects with a clear note are tuned. Noise effects have no note to tune. Fine-tune a pad with its TUNE knob. |
| You want a pattern in every song, not just this one | SAUCE: SAVE AS MY GROOVE. It's then under MY GROOVES on SAUCE, in BUILD's groove list and on the MY KITS page. |
| One of your grooves plays on BUILD's kit, not the sounds you made it with | SAUCE: MY GROOVES, point at the groove and pick "With its original kit" (or press ORIGINAL on the KIT row). BUILD's kits stay as they are. Grooves saved before 1.0.29 get their kit the next time you SAVE them. |
| One of your grooves changed or is gone, and you want it back | MY KITS > MY GROOVES > BACKUPS...: every version from before a save, rename or delete is there. Pick one to bring it back as a groove of its own. |
| You want to change a groove BUILD is playing | Press EDIT IN SAUCE next to BUILD's groove list. |
| You saved your version and want BUILD to use it instead of the original | Pick it in BUILD's groove list (MY GROOVES section), or press USE ON BUILD on the MY KITS page. Next time, save with SAVE & REPLACE ON BUILD. |
| You moved or renamed your drum folders | Remove the old folder on the LIBRARY page and add it again. Saved kits point at the old file locations. |
| The first scan takes a while | Every sound is analysed once. Later scans only look at new files, and you can keep working meanwhile. |

## Quick reference card

**Keys and clicks**

| Do this | To |
| --- | --- |
| F1 or the ? button | Open this manual |
| Space | Play / stop the preview groove (on SAUCE: the pattern you're looking at) |
| Click a drum's name (SAUCE) | Hear that drum |
| Drag a drum's name (SAUCE) | Just that drum's MIDI into your DAW (or every lit drum's, when it's lit) |
| Shift-click a drum's name (SAUCE; Ctrl-click too) | Light it up, or turn it off: drag a lit name for all the lit drums together |
| Click a step (SAUCE) | Add or take away a hit; drag along the row for several |
| Right-click a step (SAUCE) | Hard, medium, soft |
| Ctrl-click a step (SAUCE; Alt-click on a Mac) | A roll: 2 quick hits, then 3 (triplet), then 1 |
| Enter (in the description box) | Generate kits |
| Esc | Close the manual, the export panel, the cloud panel or the Manually pick list |
| Double-click a slider or knob | Reset it |
| Click the logo | Switch dark / light |
| Right-click a sound (LIBRARY) | Fix its type, favourite it, ban it, put it on a pad |
| Right-click an effect (FX) | Set its kind, hear it in time, show the file |
| Space (FX) | Play the effect you picked |
| Drag a pad to your DAW | Use that one sound |
| Drop a file on a pad | Replace that pad's sound |
| Right-click a pad | Manually pick from every sound of its kind (best fit first), lock, favourite, clear |
| Drop a .mid on SAUCE | Make it one of MY GROOVES (from Song Savant, your DAW...) |
| Drop a song on IMPORT SONG or YOUR SONG | Import it: its key and tempo (and a MIDI file's drums) |

**Pad map** (export file numbers and MIDI notes; shown as C1 = MIDI note 36, the Cubase, Live and Logic naming)

| File | Pad | Note |
| --- | --- | --- |
| 01 | Kick | C1 (36) |
| 02 | Rim | C#1 (37) |
| 03 | Snare | D1 (38) |
| 04 | Clap | D#1 (39) |
| 05 | Snare 2 | E1 (40) |
| 06 | Floor Tom 2 | F1 (41) |
| 07 | Closed Hat | F#1 (42) |
| 08 | Floor Tom | G1 (43) |
| 09 | Pedal Hat | G#1 (44) |
| 10 | Low Tom | A1 (45) |
| 11 | Open Hat | A#1 (46) |
| 12 | Mid Tom | B1 (47) |
| 13 | Hi-Mid Tom | C2 (48) |
| 14 | Crash | C#2 (49) |
| 15 | High Tom | D2 (50) |
| 16 | Ride | D#2 (51) |
| 17 | 808 | E2 (52) |
| 18 | Perc 1 | F2 (53) |
| 19 | Perc 2 | F#2 (54) |
| 20 | Perc 3 | G2 (55) |
| 21 | FX 1 | G#2 (56) |
| 22 | FX 2 | A2 (57) |
| 23 | Kick 2 | A#2 (58) |
| 24 | 808 2 | B2 (59) |
| 25 | Closed Hat 2 | C3 (60) |
| 26 | Open Hat 2 | C#3 (61) |
| 27 | FX 3 | D3 (62) |
| 28 | Clap 2 | D#3 (63) |
| 29 | Rim 2 | E3 (64) |
| 30 | Crash 2 | F3 (65) |
| 31 | Ride 2 | F#3 (66) |
| 32 | Perc 4 | G3 (67) |
| 33 | FX 4 | G#3 (68) |

**Song FX** (the song's effects, in the export's **Song FX** folder; every kit plays the ones its size has)

| File | Pad | Note |
| --- | --- | --- |
| Song FX/01 | Song FX 1 | A3 (69) |
| Song FX/02 | Song FX 2 | A#3 (70) |
| Song FX/03 | Song FX 3 | B3 (71) |
| Song FX/04 | Song FX 4 | C4 (72) |
| Song FX/05 | Song FX 5 | C#4 (73) |
| Song FX/06 | Song FX 6 | D4 (74) |
| Song FX/07 | Song FX 7 | D#4 (75) |
| Song FX/08 | Song FX 8 | E4 (76) |

Files 23 to 27 come with a 23-sound kit, 23 to 33 with a 32-sound kit (KIT SIZE). In a 17-sound kit, Snare 2, Floor Tom 2, Low Tom and Hi-Mid Tom are variations of a main pad (tuned down or a little quieter), and the Pedal Hat always is (a shorter, quieter closed hat), so General MIDI grooves always find a sound. A bigger kit puts its real second snare on Snare 2 (E1), and a 32-sound kit its second toms on Floor Tom 2, Low Tom and Hi-Mid Tom. Closed Hat 2 and Open Hat 2 go in the hats' choke group.

**Patterns on a smaller kit.** A pattern made on a bigger kit can use sounds a smaller kit hasn't got (Kick 2, Clap 2, FX 4...). They aren't silent: each plays the sound it falls back to on that kit. Kick 2 plays the kick, 808 2 the 808, Clap 2 the clap, Rim 2 the rim, Closed Hat 2 and Open Hat 2 the hats, Crash 2 and Ride 2 the crash and ride, FX 3 plays FX 1, FX 4 plays FX 2 (or FX 1), Perc 4 the percussion before it. On SAUCE such a row says so beside its name ("plays Clap"). SAUCE's DRAG MIDI and the export's Groove MIDI put those hits on the note of the sound they fall back to, so the files you exported for a smaller kit play every hit in your sampler. Pads a kit has left empty on purpose (PERC 0 or 1, FX switched off, LOW END on KICK) stay silent, and the row says "no sound". To put a row's hits on another drum for good, right-click its name on SAUCE (Move its hits to...).
