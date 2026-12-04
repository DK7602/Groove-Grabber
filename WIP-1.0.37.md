# WIP 1.0.37: move a row on SAUCE, and second sounds fall back on a smaller kit

User asked for both ("both please") after a pattern made on a 32-sound kit had silent rows (FX 4, Clap 2, Rim 2,
Open Hat 2) on a 17-sound kit.

Design
- fallbackSlot (Slot): kick2->kick, bass808_2->bass808, clap2->clap, rim2->rim, closedHat2->closedHat,
  openHat2->openHat, crash2->crash, ride2->ride, perc4->perc3->perc2->perc1, fx3->fx1, fx4->fx2->fx1 (snare2 and the
  second toms keep their PadDef stand-ins). Kit::soundingSlot (s): s if it has a sound and is in the kit's size,
  else down the chain; Kit::padSound uses it (stand-in first, shaped; fallback not shaped). renderPad: pads beyond
  the size play the fallback (bank pads as before).
- grooveToMidi (g, bpm, swing, times, const Kit*): a note with no file in that kit's export (beyond padCount) goes
  to the sounding slot's note. SAUCE's DRAG MIDI (kitOnSauce) and the export's Groove MIDI pass the kit.
- SAUCE: a row's note label says "plays FX 2" / "no sound" (PatternGrid laneHint). Right-click a row's name: MOVE
  <ROW>'S HITS TO (the kit's sounding drums), Clear this row. Merge: a step the target already has keeps the target.
  UNDO. Test hook moveLane.

Checklist
- [x] core (fallback, padSound, renderPad, MIDI) + engine tests
- [x] SAUCE (hint, menu, moveLane) + screen tests + screenshots
- [x] manual, CLAUDE.md, version 1.0.37, host test, release, CI, Song Savant message
