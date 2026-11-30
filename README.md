# GreenC Producer

GreenC Producer is a native Windows editor for video, audio production, and live DJ sets.

<p>
  <a href="https://github.com/scriptmaster/greenc-producer"><img src="assets/badges/source.png" height="23" alt="Public GitHub source"></a>
  <a href="https://github.com/scriptmaster/greenc-producer/actions/runs/46347441537/job/141612968763"><img src="assets/badges/defender.png" height="23" alt="Microsoft Defender found no threats in the tested release"></a>
  <a href="https://github.com/scriptmaster/greenc-producer/actions/runs/46347441537/job/141612968428"><img src="assets/badges/osv.png" height="23" alt="OSV.dev returned zero matches for the queried reference"></a>
  <a href="https://github.com/scriptmaster/greenc-producer/actions/workflows/security.yml"><img src="assets/badges/codeql.png" height="23" alt="CodeQL source analysis"></a>
  <a href="https://github.com/scriptmaster/greenc-producer/pull/1#pullrequestreview-6106599086"><img src="assets/badges/copilot.png" height="23" alt="GitHub Copilot review"></a>
</p>

[Windows downloads](https://producer.in.msheriff.com/downloads/) · [Quick start](https://producer.in.msheriff.com/docs/) · [Support](https://producer.in.msheriff.com/support.html) · [Dated security evidence](https://producer.in.msheriff.com/security.html)

## Build from source

Build with the GreenC compiler and MinGW-w64 GCC on Windows. Run `make` from this directory. The default `GREENC_ROOT` is `C:/Projects/greenc`. The build lowers the GreenC entry point and app modules to C and links the native `greenc_producer.exe` in this directory. The runtime uses Windows system libraries.

The [GreenC compiler repository](https://github.com/scriptmaster/greenc) supplies the compiler and Windows support libraries. The app's JSON reader is under `vendor/data-json`. Build outputs and personal media are excluded from this source repository.

Release hashes, scan dates and the scope of security checks are documented on the [security page](https://producer.in.msheriff.com/security.html).

## Windows installer

Download the x64 MSI from [producer.in.msheriff.com](https://producer.in.msheriff.com/).
It installs the embedded executable for the current Windows user and adds a
Start menu shortcut. To build the MSI after building the executable, run
`pwsh -File tools/build-installer.ps1`. The installer lands in `build/release`.
The downloaded MSI is unsigned.

## Live performance

Select a number pad and choose **+ Local**, or enter a YouTube URL or a search and choose a result. YouTube videos are fetched in the background and cached in the library's `Live` directory. Pad assignments are stored separately from the open project.

Press a number to switch tracks or toggle the selected track. Shift plus a number fades, Ctrl plus a number queues, and Space toggles the active deck. Double-click a track in the list to queue or remove it. The queue advances at the end of a track. Drag the platter for a momentary speed change or use the speed slider to keep the adjustment.

Set `GREENCP_MEDIA` to a directory containing the demo and its media to test safely. Set `GREENCP_START_PROJECT` to the project's filename or leave it empty to use that library's active project. Open and Save .pjn also work from the header. Play and pause local preview pictures by clicking them or pressing Space. Click or drag the seconds ruler, move clips, and undo or redo with Ctrl+Z, Ctrl+Shift+Z and Ctrl+Y.

Select a timeline clip to rename it in Sampling. Click the name field next to
**+ Timeline**, type the new name, and press Enter. For a new sample, mark a
range, fill in **Clip name**, and click **+ Timeline**.

In **Timeline**, scrub to an overlap of two video clips. **Inset** shrinks the
top clip over the clip below it. Drag the inset to position it and scroll
over it to resize. The project saves placement for its primary canvas, or
for the first enabled canvas if no primary is set.

In **Audio**, drag a rectangle in Regions mode, or hold Shift when starting inside another region. Drag its right edge to resize it. Use **Notes** to place notes or drag to give them duration. Right-click a note to remove it. Select a region and use the instrument dropdown to add and compare sounds without editing pitches. **Duplicate** copies its notes, size and instrument choices to the next beat and roll you click. **+ Piano roll** adds a stacked roll. The overview scrollbar and zoom buttons move or scale all rolls together. Use the wheel over the keys to move up or down in pitch and Shift+wheel to scroll time. All rolls use one clock. The editor saves them under `audioScore` and can read old music blocks into the new workspace.

The application shares GreenC's window, input and native dialog code with the editor. The editor's OpenGL presenter displays its CPU canvas. Producer's Direct2D backend additionally draws antialiased rounded controls and scales video textures. DirectWrite shapes Segoe UI labels. Media Foundation decodes local picture frames and source waveform peaks on workers. The decoder keeps the latest frame in memory and the drawing backend uploads a texture when the frame changes. There is no preview encode during local frame playback.

The header refreshes every two seconds. CPU counters are sampled once per second and the display uses the total busy time divided by the total measured processor time. Buffer and available RAM are sampled only on the display refresh.

## Render and publish

Open the desired resolutions from **Canvases** in **Timeline**. Play or scrub
until the open canvases display the composition. **Export** queues exactly that
set. After editing the timeline or changing the open set, preview it again.

The **Render** tab shows two jobs running in parallel, with stage, progress,
elapsed time, estimated time and worker CPU. Exports go to the Windows Videos
library under Greenc, or the library set by `GREENCP_MEDIA`. Jobs encode H.264
video and stereo AAC with Windows Media Foundation. **WAV mix** creates a
48 kHz stereo PCM file. On a finished row, **Play** opens the file in Sampling,
**Open folder** reveals it in Explorer, and **Upload** opens the destination picker.

For direct account connection, configure the platform's approved OAuth app
and restart Producer. YouTube uses `GREENCP_YOUTUBE_CLIENT_ID` and, when the
client requires it, `GREENCP_YOUTUBE_CLIENT_SECRET`. LinkedIn native PKCE uses
`GREENCP_LINKEDIN_CLIENT_ID`. SoundCloud uses `GREENCP_SOUNDCLOUD_CLIENT_ID`,
`GREENCP_SOUNDCLOUD_CLIENT_SECRET`, and a registered loopback callback of
`http://127.0.0.1:7912/callback`. Set the provider-specific
`GREENCP_YOUTUBE_CALLBACK_PORT`, `GREENCP_LINKEDIN_CALLBACK_PORT` or
`GREENCP_SOUNDCLOUD_CALLBACK_PORT` when the registered redirect uses a fixed
port. Connect opens the default browser and finishes in Producer.

Instagram requires a professional account. Supply `GREENCP_INSTAGRAM_ACCOUNT_ID`
and a Page token with content publishing access in `GREENCP_INSTAGRAM_PAGE_TOKEN`.
Twitch opens Video Producer for the upload. YouTube and SoundCloud default
to private. LinkedIn publishes a member post and Instagram publishes a Reel.
SoundCloud accepts the WAV from **WAV mix**. Render it from the same edit to
enable SoundCloud on a video upload row. Select **Upload selected** to send
the chosen file to the enabled destinations.

## C library choices

- Clay can manage layout for resizable panels and toolbars. It can emit draw commands for the existing drawing backend. Custom curves, waveforms, timeline input and video stay in Producer. [Clay](https://github.com/nicbarker/clay)
- LVGL includes styled widgets and input handling. Adopting it would require integrating its widget and rendering model with the editor's custom timelines and window behavior. [LVGL](https://github.com/lvgl/lvgl)
- Direct2D and DirectWrite provide the Windows drawing primitives, GPU-backed rendering where available and system-font shaping. Sokol or NanoVG are options for a cross-platform GPU drawing layer, with layout and media handled separately. [Direct2D and DirectWrite](https://learn.microsoft.com/en-us/windows/win32/direct2d/direct2d-and-directwrite) · [Sokol](https://github.com/floooh/sokol) · [NanoVG](https://github.com/memononen/nanovg)
- QOI is suitable for shipped lossless RGBA sprite atlases. The reference benchmark reports roughly 3–4× faster decoding and 20–50× faster encoding than PNG. The current dials use vector geometry. [QOI benchmarks](https://qoiformat.org/)

## Current scope

This is a development build. It has a persistent timeline, local video frames, source waveforms, basic range and clip edits, round controls for fade and gain, undo and redo, and a project round trip that preserves existing music, titles and embedded media. It composites overlapping video clips and saved title text in the project preview canvas. Piano rolls use six built-in synthesized sounds. The native file preview has a 32 MiB PCM budget and mixes overlapping clips from one active file at a time. Source browsing, the full Text editor, custom instruments, and embedded-only media restoration remain open. The earlier WebView and WPF editions are under `archive/legacy` in the installed example.

Copy only `greenc_producer.exe` to run the current Windows application. Media and `.pjn` files belong in the project library. The archived Python tools are under `archive/legacy/tools`.

The Producer icon combines a P, a play triangle, and a music note. Its artwork is `assets/producer-icon.png`. The build embeds the Windows icon sizes from `assets/producer.ico`.
