# Audio architecture and operation

## Playback

A 48,000-frame project clock keeps edits stable as hardware and export rates change. A double cursor advances by 48,000 divided by the active rate at each device sample. The engine splits incoming buffers at loop boundaries and at the maximum prepared quantum. Audio clips read shared, decoded sample buffers at their original rate using linear interpolation. Clip gain, trim, loop period and linear fades apply on the project timeline. Overlapping clips sum. No disk reads take place in the native renderer.

One engine instance supports a single rendering thread. Use a separate instance and independent plug-in instances for export. Configure offline processing with `prepare` before `process`. Live hardware configures the same renderer through JUCE device callbacks. Playback can continue without an input device. Monitoring and capture use the first two enabled input channels. A single input is copied to both channels. Stereo uses the first two enabled outputs. One output receives the average. Extra output channels are silent.

## Routing

Track IDs are stable across edits. Output ID zero leads to the master, send ID zero disables the send. Both paths participate in a topological sort. Duplicate IDs, missing destinations, self-routing and indirect cycles reject the entire update. The previous graph remains active. Solo includes upstream sources and downstream paths. Muted channels feed neither output nor sends.

A track adds input monitoring, scheduled clips and voices to its received audio. The external insert precedes the ordered internal rack. Width, mono and polarity precede the pre-fader send. Gain and stereo balance precede the post-fader send. Gain, pan and send curves interpolate at sample time. Synth cutoff and insert parameters follow their lanes once per render quantum. Meters report stereo peak and RMS levels, master mono history and maximum dynamics reduction across channels.

For ducking, insert **Sidechain Compressor** on the channel to attenuate. Route a send from the trigger track to this destination and increase the send level. Incoming sends now feed the detector exclusively. Ordinary output routes remain audible. Bypass preserves this separation. Remove the insert to return to normal send summation. With no send routed to it, the compressor responds to its own track. Its envelope is stereo linked.

## Publication and real-time boundaries

The control thread validates and constructs each graph before publication. Unchanged tracks reuse buffers, voices and matching insert histories. Publication swaps an atomic pointer. One monotonically advancing epoch marks callback entry and exit. Retired graphs referenced by that callback stay owned on the control side until a later publication or destruction. The control mutex serializes configuration and edits only.

The inner renderer uses preallocated sample buffers, insert histories, MIDI storage and a bounded lock-free inbox for short MIDI messages. Queue overflow requests an all-sound-off. Live messages enter at the next callback boundary. Device drivers, the JUCE device manager and third-party plug-ins have their own scheduling and allocation behaviour. No hard real-time guarantee applies.

## Capture

Record to a **new** local WAV path. The take is stereo 24-bit PCM at device rate. The callback feeds a 524,288-frame ring buffer. A separate writer drains it and requests a header checkpoint about once a second. Input loss, device interruption, FIFO overrun or disk failure report an error through the take. Preserve any partial WAV for recovery. Never delete a partial take before checking it.

The optional count-in holds the project cursor at the intended recording start, including frame zero. It emits a separate metronome until the selected number of bars has elapsed. Punch-in locates the cursor. Bounded punch-out suppresses project looping, caps the recording length to the sample-rounded interval and suspends transport. The host should call `finish()` when recording is true and playing is false. Ordinary looping creates a continuous file for host-side slicing. The start timestamp or input trim compensates for reported input and output latency. Hardware calibration is still required to verify physical alignment.

## Verification and limits

`testAudio()` exercises numerical behaviour of every catalogue entry, wet/dry and bypass paths, feedback rejection, sidechain separation, transport, clip timing, changing rate, metering, automation, concurrent publication, synthetic input, count-in, punch boundaries and decoded WAV contents. `benchmarkAudio()` renders four seconds each at 48 and 96 kHz, 256 samples per block, with 8, 16 and 32 tracks. Half the tracks use synth voices and half share a stereo sample. Every track runs EQ and compression, and one in four runs delay. Wall ratio is elapsed time divided by rendered duration. Late blocks exceeded one block duration on the test machine. This synthetic null-backend measurement excludes physical devices, disk and third-party processors.

The engine currently supports stereo, one input pair per take, one send per channel, up to 48 tracks and six internal inserts per track. Large decoded files use RAM. Linear resampling can alias when downsampling. The short-window pitch shifter is a creative effect. These tests do not certify driver latency, plug-in stability, long-session reliability or physical dropout rates.
