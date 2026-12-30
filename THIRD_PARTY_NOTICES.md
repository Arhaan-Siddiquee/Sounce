# Distribution inventory

Sounce is distributed under the GNU Affero General Public License version 3 only. LICENSE contains the full terms. The Windows package carries the JUCE license and JUCE.spdx.json inventory in Notices. The matching JUCE archive includes all upstream source headers and attribution notices. No proprietary sample pack, manufacturer's artwork or third-party plug-in binary is shipped.

| Component | License or role |
| --- | --- |
| JUCE 9.0.7, Raw Material Software Limited | AGPL-3.0-only option. [License](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md) and [dependency inventory](https://github.com/juce-framework/JUCE/blob/9.0.7/JUCE.spdx.json) |
| VST3 SDK, Steinberg Media Technologies GmbH | MIT. Copyright and permission notice in Notices/VST3.txt. VST is a trademark of Steinberg Media Technologies GmbH. |
| JUCE WAV, AIFF and MP3 readers | JUCE module license. No MP3 encoder supplied. |
| FLAC, libogg, libvorbis, Opus, opusfile, libopusenc | BSD-3-Clause. Upstream source and notices included with JUCE. |
| HarfBuzz, LunaSVG, PlutoVG, SheenBidi | MIT variants and Apache-2.0 |
| JPEG, PNG, WebP, zlib | IJG, libpng-2.0, BSD-3-Clause and Zlib. This software is based in part on the work of the Independent JPEG Group. |
| ASIO, AAX, VST2, proprietary plug-ins | Disabled or absent from the application. Upstream JUCE includes optional SDK files with their own notices. |
| Windows system libraries, Visual C++ runtime | Windows system APIs and redistributable runtime via the Visual Studio build tools. Static MSVC runtime selected. |
| CMake, Visual Studio 2022, Inno Setup 6, GitHub Actions | Build and packaging tools. Inno Setup creates the installer and uninstaller under its [license](https://jrsoftware.org/files/is/license.txt). |

The native kit, instrument patches, pattern data, vector mark and panel art were created for this project. No audio or branding was extracted from the hardware reference. The current library uses file navigation with small preference records. No database server, SQLite runtime or analytics SDK is included.
