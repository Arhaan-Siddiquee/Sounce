# Implementation and verification

Branch **main**. Windows preview **v0.1.0-preview.1**. The tag identifies the source used to package the preview. Check the matching [workflow run](https://github.com/Arhaan-Siddiquee/Sounce/actions/workflows/windows.yml) for installer and runtime results. Only a successful package and install test permits publication. Release commit [a1cd869](https://github.com/Arhaan-Siddiquee/Sounce/commit/a1cd86910402318bd5d4e58b88494adc71e14f5e) passed [Windows verification and publication](https://github.com/Arhaan-Siddiquee/Sounce/actions/runs/52678736464). The main branch also carries the download site and subsequent verification notes.

| Area | Status | Evidence and limits |
| --- | --- | --- |
| Native C++20 engine and null backend | Complete and tested | Actual buffers, scheduling, loop boundaries, changing rate, snapshot publishing and device-independent playback |
| Audio recording | Partial | Synthetic input, disk writer, punch, count-in and reopened WAV tested. Physical recording, latency calibration, long captures and device disconnects still need hardware. One pair at a time. Basic loop lanes and manual comping. |
| Stereo routing and internal effects | Complete and tested | Cycle rejection, send paths, sidechain, peaks, RMS and numerical tests over the processor catalogue. Up to 48 tracks, one send and six built-in slots each. |
| Arrangement and groups | Partial | Move, split, trim, slip, fades, overlap, ripple delete, markers, regions, multi-select and group gain. Folder tracks are routing destinations. Global tempo and meter, no tempo map or dynamic VCA. |
| Instruments and MIDI editors | Complete and tested | Synth, synthesized drum kit, sampler, piano, step and CC editing. All 15 starters produce audio. See MIDI.md for limits. |
| Hardware MIDI | Partial | Device selector, live input, recording, Learn and live output or thru. Hardware validation and external sequencing remain. MIDI import combines tracks and fits the session tempo. |
| Save and recovery | Complete and tested | Version 1, JSON, media copying, missing references, rolling backup, archive, recovery round trip and future-version rejection. One active project. |
| Export | Partial | Reopened stereo WAV, normalized mono FLAC region and MIDI round trip. Cancel preserves the existing file. Batch stems and loudness metering implemented. No MP3 encoding. Loudness has no independent certification. |
| Flow, Studio, OLED, surface and controls | Implemented | Offscreen JUCE paint and interaction tests. Full Windows manual testing, accessibility and high-DPI tuning pending. |
| Automation | Partial | Drawn and editable gain, pan, send, synth cutoff and FX lanes. No write/latch recording, spline tools or envelope follower mapping. |
| VST3 | Partial | Directory discovery, filtering, favorites, load guard, editor, parameters, state and offline restore. One stereo insert and first class per bundle. In-process. No sandbox or delay compensation. Linux VST3 gain and state round trip verified. Vendor and Windows validation pending. |
| Library, presets, preferences and helpers | Implemented | Live preview, file navigation, tags, favorites, chains, search, gain comparison, silence detection, custom shortcuts and local settings. Manual verification pending. |
| Windows installer | Complete and tested | Windows CI verified setup, installed binary hash, self-test, launch, uninstaller and portable launch. Unsigned build. |
| ASIO, physical multichannel I/O | Not started | WASAPI via JUCE is the primary Windows backend. |
| Public downloads | Verified | Downloaded the installer, portable ZIP, both source archives, benchmark and checksum file from [GitHub Releases](https://github.com/Arhaan-Siddiquee/Sounce/releases/tag/v0.1.0-preview.1) without authentication. All five SHA-256 hashes matched. |

## Tests and performance

The integrated Linux Release build with GCC 14.2 and JUCE 9.0.7 passed CTest. The journey captured test input, split and automated a clip, added a synth, saved, reopened, rendered and played the output through a fresh null engine. The verification run measured -10.5 dBFS peak, -17.9 dB RMS and -13.2 LUFS. These figures describe the test mix only.

[Verification details](VERIFICATION.md) include the 30-minute synthetic recording and VST3 fixture tests.

[Linux measurements](linux-benchmark.csv) cover four seconds per case with 256-frame callbacks and mixed instrument and audio channels. At 48 kHz the measured wall ratios were 0.028, 0.057 and 0.136 for 8, 16 and 32 tracks. Four 32-track blocks exceeded their deadline. At 96 kHz the ratios were 0.054, 0.112 and 0.256. Sixteen 32-track blocks exceeded their deadline. Shared runner scheduling affects these timings. No physical driver was connected. The [Windows runner measurements](windows-benchmark.csv) recorded no missed deadlines across the six synthetic cases. At 32 tracks the measured wall ratios were 0.082 at 48 kHz and 0.162 at 96 kHz. The very different worst-block timings across hosts show why these runs do not establish a safe hardware track count.

## Next engineering checks

Test a physical Windows input and MIDI controller, WASAPI device switches, real VST3 bundles, extended recording and project recovery under disk pressure. Prioritize streaming for long media, controller playback, latency compensation, automation writing and plug-in isolation. Source audio is decoded into RAM, capped at 100 million frames per file and 400 million decoded frames per project on reopen. Keep important work backed up separately.
