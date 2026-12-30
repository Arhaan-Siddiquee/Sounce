# Playing instruments

Select a synth, sampler or drum track. Choose a pattern from the clip selector or create one at the playhead. The instrument, piano and step pages edit the same track.

## Piano and steps

* Click an empty piano cell and drag right to set duration. Drag the face of a note to move it or its right edge to resize. Hold Alt to move or resize freely. Right-click to remove a note.
* Click a key on the left to audition it. Use the octave keys or scroll empty space to change the pitch range.
* Steps shows 16 cells per page. Click to add or remove a hit. Drum tracks map to five pads. Pitched tracks show five neighbouring notes.
* Scroll over a hit or drag its lower bar to set velocity. For a chord, click the note first to select the desired velocity stem.
* Grid sets subdivisions per beat. Use 3 or 6 for triplets. The arrows page through the source pattern. Loop repetitions share that source.
* Quantize snaps the entire pattern. Swing snaps notes then shifts alternate steps. At 50% the spacing is straight. Humanize varies the onset within 6% of a step and varies the velocity by up to 7 percentage points. These edits support undo.
* Choose a controller in place of velocity, then click or drag along the lower lane. Right-click a cell to clear its controller events. The instrument responds to pitch bend, modulation (CC 1), volume (7), pan (10), expression (11), sustain (64) and synth brightness (74). Additional CC data can drive compatible plug-ins.

## Instrument panel

The keys under the dials audition the selected sound. Use vertical drag, Shift for fine adjustment, a wheel to nudge or double-click to reset. Factory applies a full synth patch. OSC changes only the waveform.

* Synth uses 24 voices with up to four detuned oscillators each. Six harmonic recipes generate band-limited wavetables at startup. Envelope settings shape volume, the low-pass filter controls brightness and vibrato modulates pitch. Bend range is two semitones each way.
* The drum rack synthesises its initial kit. Strike a pad or load an audio file on it. Tune transposes every pad.

| Pad | MIDI key | Alternate keys |
| --- | --- | --- |
| Kick | 36 | 35 |
| Snare | 38 | 37, 40 |
| Clap | 39 | |
| Hat | 42 | 44, 46 for a longer tail |
| Percussion | 45 | Other keys |

* Sampler loads one keyboard-mapped mono or stereo source. Root plays at the original pitch when Tune is zero. Start and End trim non-destructively. REV reverses the window. LOOP repeats while held and during release. With LOOP off, 1 SHOT ignores note-offs.
* The fifteen built-in starters use original note events and native instruments. Recording templates include a quiet two-bar guide routed separately from the armed input. Turn down or mute the Cue bed bus to work without it.

## Engineering limits

Project positions use 48 kHz frames. Blocks map onto the device clock with fractional positions. Each instrument track has its own voice pool. The oldest releasing voice is reused first. Sustain, pitch and controllers share one state across the track. Seeking retriggers held pitched notes and restores the latest controller values in the current pattern. It does not reconstruct the previous oscillator, sample or effect phase. Drum transients do not retrigger mid-note on seek.

The caller must reserve MIDI storage before entering the callback. A safety limit of 2,048 scheduled messages and 131,072 event inspections per track per block sends All Sound Off when exceeded. Split exceptionally dense MIDI files into smaller clips. Sample interpolation is linear. The sampler has a single zone, no time stretching and no external wavetable import. The editor has no per-note MPE or multi-note selection.
