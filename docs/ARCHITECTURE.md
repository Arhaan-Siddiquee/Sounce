# Sounce signal path

The UI edits a Project on the message thread. Audio and instrument assets are immutable, shared PCM. All positions use signed 64-bit frames on a 48 kHz project clock. Device rate and export rate are independent. A clip reads from offset plus elapsed frames. A nonzero loop length wraps source time. Track IDs, unlike display positions, survive reorder and save.

Host is the boundary for edits, selection, transport, MIDI and commands. Each gesture snapshots once for undo and publishes edits to the engine. Studio borrows the arrangement, MIDI and automation panels. UI reads meter snapshots and never reads active DSP buffers.

The engine combines clip audio and instrument voices on each track, processes inserts and routes to dependencies before summing the master. Offline render drives the same block callback with a separate engine. Device input is recorded to disk, then reimported. Session JSON references files beside the manifest so PCM never enters undo or JSON as text.
