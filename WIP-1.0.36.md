# WIP 1.0.36: HALF SPEED on SAUCE (each box an 8th)

Why: the owner entered a beat box for box from another app's half-time grid (each box an 8th at 140). Groove
Grabber plays boxes as 16ths, so it was twice as fast at 140. User said "yes do your recommendation":
a HALF SPEED switch on SAUCE, saved with each pattern; SAUCE, DRAG MIDI, BUILD and the export all follow it;
the grid stays as typed; the count over it reads "1 & 2 &".

Design
- Groove::halfSpeed (bool); Groove::playedBeats() = lengthBeats * 2 when on. Hits stay in grid beats.
- KitPlayer: time beats vs grid beats (k = 2): scheduleGroove converts, displayBeat in grid beats, seekGroove takes
  grid beats, the wrap uses the played length. Swing stays on the boxes.
- grooveToMidi: positions and length x2.
- Edits: editGroove keeps halfSpeed (param -1 keep); state "grooveHalfSpeed"; My Grooves file "halfSpeed",
  update takes it; undo Snapshot; setGrooveHalfSpeed.
- Coach: tempo / 2 for a half-speed pattern. DRAG MIDI label: played bars.
- SAUCE: HALF SPEED toggle beside HALF TIME / DOUBLE TIME; timeline "1 & 2 &".

Checklist
- [x] core (Groove, player, MIDI, My Grooves) + engine tests
- [x] processor (edits, state) + SAUCE UI + screen tests + screenshots
- [ ] manual, CLAUDE.md, version 1.0.36, host test, release, CI
