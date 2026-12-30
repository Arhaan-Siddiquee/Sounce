# SOUNCE

A native Windows music workstation with a multitrack arrangement, physical-style controls and a choice of guided or detailed editing. This is the **0.1.0 development preview**. Keep independent backups. Do a short test recording before a session.

[Sounce website](https://sounce-studio-win.rationalgrove8.chatgpt.site/) · [Windows installer](https://github.com/Arhaan-Siddiquee/Sounce/releases/download/v0.1.0-preview.1/Sounce-0.1.0-Windows-x64-Setup.exe) · [Portable ZIP](https://github.com/Arhaan-Siddiquee/Sounce/releases/download/v0.1.0-preview.1/Sounce-0.1.0-Windows-x64-Portable.zip) · [Release](https://github.com/Arhaan-Siddiquee/Sounce/releases/tag/v0.1.0-preview.1)

[Controls](docs/CONTROLS.md) · [Instruments](docs/MIDI.md) · [Audio](docs/AUDIO.md) · [Verification and limits](docs/IMPLEMENTATION_STATUS.md)

![Sounce studio with the Heat panel](site/Sounce-6.png)

## Install on Windows 10 or 11 x64

Choose the setup executable from the preview release, or extract the entire portable ZIP and open Sounce.exe. Setup installs to your user profile and creates Start menu entries. Windows may warn about an unsigned publisher. Check the file against SHA256SUMS.txt with PowerShell before opening it. The preview has no code-signing certificate. Use Windows Installed Apps to uninstall. Your sessions, recordings and settings remain in your profile. The portable build also stores preferences in your profile.

Use a WASAPI-compatible output and a microphone or interface for recording. MIDI devices and plug-ins are optional. The app needs no account, ongoing network connection, development environment or proprietary DAW. Start with a 256 or 512 sample buffer. If performance drops, increase the buffer or reduce track count. Decoded samples occupy memory.

## Make a first mix

1. Click **Audio** to select the device, channels, sample rate and buffer. Press Space to listen to the opening Lo-Fi session. Stop returns to the beginning. **Flow** offers guided starts and **File** has all 15 templates.
2. Click **+ Track** above the arrangement to add a synth or drum track. Double-click an empty lane, open **Piano Roll** or **Steps** and draw notes. The instrument keyboard auditions the patch. Use **Library** to preview and tag local recordings or drop a file onto the workspace.
3. Drag clips horizontally. Drag a lower side edge to trim, a top corner for a fade or hold Alt and drag to slip the source. Shift-click adds to a selection. Right-click a clip for crossfades, gain, moving between compatible tracks and source looping. Extend its edge to repeat it. **Ripple** shifts later clips on deletion.
4. Click the ruler to seek. Shift-click sets the loop start and Alt-click sets the end. Right-click the ruler to create a marker or name a region. Ctrl+wheel zooms. Shift+wheel scrolls across the project. FIT restores the loop overview.
5. **Mixer** sets levels, sends and routing. Open **Heat** for drive, **FX** for the insert chain and **Mod** for automation. Click points, drag, Shift-draw or right-click to erase. Tools includes helper chains, silence marking and gain comparisons.
6. Save with Ctrl+S. Keep the .sounce file alongside its Media folder. **File > Archive** makes a ZIP for transfer. Extract it before opening Session.sounce. **Export** renders a WAV or FLAC mix, selected track, stems, loop or named regions. Choose the tail length for delay and reverb. Stems use solo routing through the master.

## Capture and recover

Enable an input in Audio. Arm the target and press R to start and again to stop. The selected armed track takes priority, then the first armed track, then the selected track. For vocals use an audio track. For MIDI choose an instrument. Use headphones before enabling input monitoring. In Tools > Preferences choose the recording folder, count-in and punch. Punch uses the loop bounds. Audio loop passes become separate tracks with later passes muted when there are enough free tracks. Otherwise the continuous WAV is retained. Split and move sections between tracks to assemble a take. Raw recordings remain in the configured folder, initially %APPDATA%\Sounce\Recordings.

The previous manual save has a .bak suffix. A timed recovery manifest lives in %APPDATA%\Sounce. Use **File > Recover autosave** after a crash and save to a new name. Check raw WAVs for an interrupted take. Relink offline files from File. A regular save updates the recovery slot. The slot references original media until you save a portable project. Keep originals and make a separate archive before cleaning up.

## External processors

Select a track, open VST3 and choose a trusted installed plug-in. A recovery snapshot precedes loading. Reopened sessions keep external code offline until you explicitly restore the saved insert on each track. A plug-in can crash the entire application. Use only plug-ins you trust. This preview hosts one stereo VST3 per channel and reports latency without compensating for it. See the status matrix for other limits.

## Keyboard

Space plays or pauses. R records, S splits, Delete removes the selection and Ctrl+D duplicates it. Home and End navigate. Tab seeks the next approximate transient. Ctrl+Z and Ctrl+Y undo and redo. Ctrl+Shift+S saves a copy. Ctrl+K searches actions and can change bindings. Use Tools > MIDI Learn, select a target and move a controller.

## Build and verify

Install Visual Studio 2022 with Desktop development with C++, the Windows SDK and CMake 3.24 or later. In a developer shell run

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release -V
./packaging/windows.ps1
```

The packaging script expects a clean checkout and Inno Setup 6. It installs and removes a temporary per-user build, so use a clean test account. The app is built under build/Sounce_artefacts/Release. CMake downloads a hash-pinned JUCE 9.0.7 archive. For an offline rebuild extract the matching JUCE source archive and pass -DFETCHCONTENT_SOURCE_DIR_JUCE=path/to/juce-src when configuring. For the packaging script place the source at build/_deps/juce-src. The verification commands --self-test, --screenshots and --benchmark use synthetic data and a null audio backend. --smoke opens a native window briefly and requires a graphical desktop.

Sounce is licensed under AGPL-3.0-only. See LICENSE and THIRD_PARTY_NOTICES.md. Corresponding source consists of the project source and the pinned JUCE source including its bundled dependencies. Provide both with any redistribution and preserve all license notices.
