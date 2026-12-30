# Engineering choices

- C++20 and JUCE 9.0.7, pinned by archive hash. Open distribution route AGPL-3.0-only. No proprietary DAW code or external factory sample libraries.
- WASAPI on Windows. ASIO disabled pending a separate SDK build and device validation. JUCE VST3 host enabled, no VST2.
- Stereo processing with bounded track and insert counts. Shared decoded media trades memory for deterministic access. Avoid unbounded file decoding and handle missing files explicitly.
- The [Sounce website](https://sounce-studio-win.rationalgrove8.chatgpt.site/) links directly to the public GitHub release. The installer, portable ZIP, corresponding source archives and checksums are available without signing in.
