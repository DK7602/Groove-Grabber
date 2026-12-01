# WIP 1.0.35: bars (1 to 4) and half time / double time

User's answers: 1. a new bar repeats the pattern from its start (A B -> A B A -> A B A B) 2. (a) hats keep their
pace (hats / ride unchanged; kick, snare and the rest spread out or squeeze in) 3. both: BUILD's play bar TIME:
HALF / NORMAL / DOUBLE (playback + export only, saved with the song) and SAUCE buttons HALF TIME / DOUBLE TIME
(edit the pattern; UNDO) 4. max 4 bars. Asked: does double time need 6 bars? No: double time keeps the bar count
(squeezed, played twice); half time doubles it, so SAUCE's HALF TIME works on 1-2 bars only (BUILD's HALF on any).

Checklist
- [x] core: withBars (repeat by the pattern's period), halfTime, doubleTime (timekeepers keep pace), grid-normalise
- [x] processor: edits keep bars (state "grooveBars"), timeFeel (state "timeFeel") on BUILD's playback + export
- [x] SAUCE: - BAR / + BAR, HALF TIME / DOUBLE TIME (UNDO); BUILD transport TIME
- [ ] tests, screenshots, manual, CLAUDE.md, version 1.0.35, host test, release, CI
- build here: GG_LINUX_MINIMAL=ON + CXXFLAGS -DJUCE_USE_XRANDR=0 ... (apt mirror down, libs missing)
