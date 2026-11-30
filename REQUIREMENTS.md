# greenc_producer v3 requirements

Use the installed v2.2 application as the visual reference. Use the original requests as the behavior reference, including requests that v2.2 only partially fulfilled. The existing v1 and v2 releases provide independent playback and project compatibility baselines.

## Build and workspace

| ID | Acceptance check |
| --- | --- |
| A1 | Build the Windows v3 application from GreenC and C source. Use the existing GreenC window and input layer. The editor and media engine run without .NET, WPF, a Python service, or an embedded WebView. An account-provider browser, system dialogs, and external media helpers are permitted where the workflow calls for them. |
| A2 | Keep one compact dark window with the library at left, an upper workspace, and the persistent main timeline at the bottom. Preserve timeline height, scroll position and project when changing tabs. |
| A3 | Use the v2 theme, panel boundaries, control bounds, spacing and typography. Keep blackish thin scrollbar rails and thumbs, contrasting dark tooltips, gold ON states and selection, and red active range markers. |
| A4 | Keep Sampling, Timeline, Text, Audio, and Render tabs together at the left, with right borders. Center Split, Source, and Editor in Sampling. Center Duplicate, Remove, Play, and Export in Timeline. Keep the canvas and follow controls at right. |
| A5 | Verify click and Space use the focused source, cut, pin, timeline, or music transport. Pause holds the position, resume continues, and typing a space in a text box works normally. |

## Sources and sampling

| ID | Acceptance check |
| --- | --- |
| S1 | Accept HTTP/HTTPS YouTube URLs, YouTube URLs without a scheme, and explicit IDs. Treat an ambiguous 11-character string and other plain text as search. Show matching results beneath the source field. Opening an empty dropdown shows the daily music chart. Pasting a link opens Sampling. |
| S2 | Preview multiple sources and pins. Keep a card with the last paused frame and position in the left library. Save downloads to the Windows Videos library. Mark a local download with a small check inside its image and use the local file for replay. Keep utility names out of the interface. |
| S3 | Split, Source, and Editor select the sampling layout. Play Before and After so the user can hear and see the effect of the cut, stream toggles or loop. Clicking a player toggles its transport. |
| S4 | Drag the whole red range to move it with constant length. Show a closed-hand cursor while moving and cue the new start. Drag grooved ends to resize with a resize cursor. Preview the first included frame at In or the last included frame before Out, and hold it after release. Play from In when playback resumes. Mark other ranges from the same source in blue. Double-click the active range to add an automatically named timeline clip. |
| S5 | Extract video or MP3 when requested. Allow an edited sample to become a clip by reference and preserve the original media. Provide voice isolation where a separation model is installed. |

## Timeline and composition

| ID | Acceptance check |
| --- | --- |
| T1 | Scrub when clicking and dragging empty timeline space. Move the yellow playhead and downward triangle immediately while the picture buffers. Keep major one-second ticks and minor subdivisions. Follow centers the playhead during playback with natural behavior at both ends, and can be toggled off. |
| T2 | Drag clips live, including across layers, with a closed-hand cursor. Keep thumbnail images in their clips. Show the selected clip in gold. Hover-scrub within a clip. Keep the current-clip properties visible and selecting a clip or active item at right opens its Sampling range. |
| T3 | Duplicate and remove clips. Independently toggle audio and video. Cut and Loop use an icon button group. Show repeats with the centered five-dot control, adjustable from 0 through 100 by drag or wheel. Show time as a flat slider. |
| T4 | Expose gain from −10 to +10 dB, fade in and fade out as knobs with their values. Draw the per-clip fade curves and grooved drag handles. Confirm playback and export apply the same gain and fades. |
| T5 | Play switches to the Timeline monitor. Show the composite and the right-hand strip of only current clip thumbnails. Draw higher video layers above lower ones and mix active audio. Preserve deliberate gaps, clipping and fades. Adjacent cuts and loop boundaries play without unintended blackouts. |
| T6 | Offer the v2 canvas presets including 720p, 1080p, 2K, 4K, landscape, vertical/Shorts/Reels, square, portrait and scope. Preview selected canvases simultaneously. Right-click a canvas toggle to make it primary and click again to restore equal allocation. |
| T7 | Resize and move layers in each preview with per-canvas transforms. Show out-of-canvas pixels dimmed or hatched in the editor. Export only the visible canvas region. |
| T8 | Undo and redo the last 100 major changes, including editing ranges, placement, settings and layout. Ctrl+Z, Ctrl+Shift+Z and Ctrl+Y restore the visible controls and project values. One drag is one history entry. Undo a typed range draft before traversing unrelated edits. |
| T9 | Keep source data, current frames and nearby preview data in bounded RAM. Start playback from the first ready image and prefetch the next frames while it runs. Avoid temporary preview encodes and unnecessary tool launches during normal playback. Show blue Buffer, available RAM and system CPU readings in that order, using the requested MB and GB steps. Sample CPU every second and display a time-weighted average every two seconds. Sample Buffer and RAM only on the display refresh. |
| T10 | Show stereo meters with the v2 yellow, white, yellow, and red progression. Play a stereo test with different L/R levels to verify independent channels. |

## Text and music

| ID | Acceptance check |
| --- | --- |
| X1 | Text shows the current design at left and built-in plus saved styles at right. Include white text on red, outline and fade-down presets. Edit family, size, foreground, background, margin, outline, opacity, vignette or fade-down, and place timed titles over the video. Preserve styles and titles through save, reload, preview and export. |
| M1 | Audio shares one scrolling beat ruler across a full-length piano canvas and optional stacked piano rolls. Draw bordered regions, resize them horizontally, assign and audition interchangeable instruments, and duplicate regions with their notes onto the same roll or another. All rolls play together through one transport. |
| M2 | Provide four built-in WAV-based drum kits. Import a WAV folder, map samples to keys, audition them, and save or open a kit as .pjn, with WAVs embedded when selected. |
| M3 | Provide volume and pan per channel and track, master volume, editable channel EQ and presets, and fade handles in the arrangement. Confirm changes in the mix and meters. |
| M4 | Add the editable music arrangement to the video timeline without requiring an intermediate MP3. Offer MP3 separately. Keep the video project and music timing in sync after reopen. |

## Projects, rendering and upload

| ID | Acceptance check |
| --- | --- |
| P1 | Read and save .pjn as JSON with arrangement data first. Reference media or embed each source once at the end. Reopen a copy of an existing reference project and a standalone embedded project. Preserve unknown fields, clip edits, cuts, styles, music, and canvas transforms on round trips. |
| P2 | Verify the supplied demo uses a single downloaded source with multiple ranges, repeat and audio-only clips, inset video, title overlays, piano and drums. Keep the source project and media safe during tests. |
| R1 | Keep Play separate from Export. Render the enabled canvases together, omitting disabled ones. Render jobs show stage, progress, elapsed time, ETA, CPU usage, failure and completion. Parallel exports must produce usable results independently. |
| R2 | A completed video plays its picture and sound immediately and is added to the library. Provide Open folder next to Play and select the file in Explorer. Preserve play, pause and seek. |
| R3 | Upload opens a picker for YouTube, Twitch, LinkedIn and Instagram. Submit selected configured destinations together with individual results. The connection flow uses provider-supported authentication and callbacks. Preserve the v2 private YouTube default, professional Instagram configuration, and Twitch Video Producer handoff where its public API does not accept uploads. Live publishing tests require test credentials and a destination selected for the test. |

## Live performance

| ID | Acceptance check |
| --- | --- |
| L1 | Show a dark neon Live workspace with rotating platters, separate local video monitors and large pads 0–9. Assign a Windows media file or a YouTube search result or URL to the selected pad. Save pad assignments independently of the open project. |
| L2 | A pad press switches decks and keeps the last position per track. Press the active pad or Space to pause and resume. Shift plus a pad fades between tracks or fades the active track out or in. Ctrl plus a pad or double-clicking a row toggles its position in the FIFO queue. Show its pad number at the right of the row. |
| L3 | Preload the next queued pad. Start it at the previous track's end or when Next is pressed. Drag a platter to jog speed temporarily and drag its speed slider for a sustained adjustment. Play a local fixture, switch decks, and check that video, mixed PCM, faders, saved positions and the queue update. |

## Visual and functional comparison

1. Capture the same local demo at the same client dimensions, Windows display scale, panel sizes, theme, timeline zoom, and playhead in both versions. Compare the client pixels without scaling either image. Include the normal window size and a narrow window.
2. Capture all five tabs, tab transitions, selected and disabled clip controls, dark tooltips, gold toggles, scrollbars at rest and under drag, the timeline ruler, active and completed render rows, all sampling layouts and the upload dialog. Record exact matching regions and keep a diff for changed pixels. Time-dependent video frames, meters and OS-drawn title bar require a synchronized capture or a separate mask reported with the result.
3. Run each acceptance check in both versions. Mark v2 omissions as baseline gaps. Mark a v3 feature verified only after its real interaction and saved or rendered output pass. Compare playback and export frames around cuts, loop seams, fades and gaps, and compare timing and RAM use on the same fixture.
