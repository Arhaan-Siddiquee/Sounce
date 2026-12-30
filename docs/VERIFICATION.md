# Preview verification notes

## Automated checks

Run Sounce with `--self-test` from a writable directory. The return code is nonzero on failure. On Windows the failure message is also written to sounce-failure.log. The suite uses temporary directories, the real engine and synthetic input. It does not require a physical audio device.

| Area | Checks |
| --- | --- |
| Audio | Null callback scheduling, routing cycles, pre/post send levels, sidechain trigger, automation, mute, solo, mix, meters, concurrent graph publication, count-in, punch, recorded WAV |
| DSP | Parameter ranges and numerical stability over the full catalogue, dry blend where applicable, time-domain and response checks |
| Instruments | Note and controller scheduling, voice rendering and stealing, velocity, sample direction and looping, hit mapping, preset output |
| Editor | Real JUCE mouse events, note placement and resize, drum sequence change, rotary limits, disabled state, page switching, automation retargeting |
| Project | All 15 template round trips, portable media after original deletion, archive contents, backup, recovery, missing media and rejection of unsupported versions |
| Delivery | WAV and FLAC decode, channel count, duration, sample rate, sample depth, non-silence, direct replay, cancellation, MIDI round trip |

Run `--screenshots` to create eight 1440 × 900 PNG files. These are snapshots of the native panels driven by a null device, with the same 136 rendered 256-frame blocks in each view. The device status and meter values are deliberately unaltered. Run `--benchmark` for the performance CSV. A synthetic callback that finishes late does not prove an audible dropout on a particular machine.

## Long media stress test

The Linux test harness linked the same engine, writer, decoder and project code as the preview. It processed 86,400,000 stereo frames, equivalent to 30 minutes at 48 kHz. The accelerated test fed 4,096-frame blocks with a 10 ms pause every 65,536 frames. It recorded the generated signal to 24-bit WAV, reopened the audio, saved a linked manifest, released its PCM, reopened it and replayed the last 4,096 frames. The file contained 518,400,104 bytes. The first decode took 3.07 seconds. Reopening, seeking and playing the final block took 2.21 seconds. Peak process RSS was 682,468 KiB. These figures describe a shared Linux test host. The run did not simulate equipment clock drift or a 30-minute wall-clock recording.

## VST3 integration

On Linux the host loaded a separately built VST3 from the JUCE 9.0.7 GainPluginDemo example. Two test samples (+0.8 and -0.4) became +0.4 and -0.2 at default gain. Setting the first exposed parameter to 0.25 produced +0.2 and -0.1. The test saved the actual plug-in state in a Sounce project, unloaded the instance, reopened the manifest offline, restored a new instance and repeated processing. The values were preserved at both 48 and 96 kHz. The generic parameter editor could be constructed. The plug-in is a test fixture and is excluded from the product. This test covers one stereo VST3 class, not vendor-specific editors or failure isolation.

## Physical-device checks still needed

1. Select WASAPI output at 44.1 and 48 kHz, then play the same session at two buffer sizes. Check for unexpected transport jumps during a device change.
2. With monitoring off, record a microphone for one minute. Verify the WAV independently, then test the monitor path with headphones. Confirm input alignment against a loopback pulse.
3. Arm a hardware MIDI keyboard. Verify note-off, sustain, pitch bend, CC Learn and live output to a second device. Save and reopen the performance.
4. Test a trusted installed VST3 on Windows. Check state recall, closing its editor and clean uninstallation. Keep copies of the session and media.
5. Test disk-full, unplug and restart recovery using disposable media and an expendable session. Confirm the backup and interrupted WAV are readable.

## Windows release check

[Windows CI run 52678736464](https://github.com/Arhaan-Siddiquee/Sounce/actions/runs/52678736464) built the x64 Release executable with Visual Studio 2022. The initial Windows run had read a single pixel before releasing a graphics context. The revised check reads the completed software bitmap and verifies surface coverage and highlights across nine editor configurations. The full suite passed, including the recording and render round trip.

The Inno Setup job installed to a unique temporary user directory, compared the installed binary to the compiled one, opened the native studio, reran acceptance from the installed copy, uninstalled it and checked removal. The extracted portable app also passed its window launch test. Publication verified SHA-256 checksums and reported six uploaded assets. The installer is 4,830,875 bytes and the portable archive is 3,863,641 bytes. These are unsigned binaries.

## Instrumentation and session lifetime

The Linux application sources and tests passed the full workflow under AddressSanitizer and UndefinedBehaviorSanitizer. LeakSanitizer could not inspect threads in the execution environment. As a separate check, a harness created and destroyed the workstation 60 times, opening each of the 15 templates and performing track and clip edits, undo and redo each time. RSS after teardown was about 9.63 MiB at cycles 10 through 60. That isolated workload excludes the native desktop window and hardware drivers. A stable RSS measurement does not establish leak freedom.
