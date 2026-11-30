# GreenC Producer

## Store listing draft

**Description**

GreenC Producer is a native Windows editor for video, music and live DJ sets. Mark cuts in Sampling, arrange clips and titles on the timeline, and export the canvas sizes you have open. Compose backing tracks in the piano roll using instruments and drum kits. In Live, assign media to ten pads, switch decks at saved positions, and crossfade to the next queued track.

Local editing works without a Producer account. Live can search and fetch YouTube media through a compatible retrieval tool installed separately on the device. Use online media that you have permission to use. Social publishing connects to the accounts and services you choose.

**Search terms**

video editing, audio editing, piano roll, video sampler, live DJ, timeline

**Privacy policy**

https://producer.in.msheriff.com/privacy.html

**Notes for certification**

Local editing and playback need no login. Use the Live tab, select a number pad, and choose + Local to attach an MP4 or WAV. A pad toggles playback, Shift plus the pad fades, and Ctrl plus the pad queues it. The native desktop app needs `runFullTrust` to open the user’s media files, decode and render media through Windows Media Foundation, play audio, and start the optional local media retrieval tool when the user requests online media. Publishing flows open the provider’s sign-in page and require a configured account.

## Package identity

Reserve GreenC Producer in Partner Center and copy Package/Identity/Name, Package/Identity/Publisher, and PublisherDisplayName from its Product identity page. Use those exact values with `build-store.ps1`. The output is unsigned for Partner Center, where Microsoft signs the Store version after certification. Use a CA-trusted publisher signature for the separate website installer.
