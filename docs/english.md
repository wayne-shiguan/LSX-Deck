# LSX Deck

[中文版](../README.md) · [Release history](../CHANGELOG.md)

A menu bar mixer for sending individual Mac apps to a KEF LSX II over AirPlay 2. Keep the system output set to the Mac or headphones. A separate volume fader controls the speaker itself.

![LSX Deck with simulated audio and player state](classic.png)

## Menu bar

<img src="menu.png" width="282" alt="Compact menu bar and panel with a simulated title, master switch and speaker volume">

The menu bar shows the song title and a switch. Click either to see the route and speaker volume. Version 3.3 temporarily removes the five buttons from the menu bar and its popover. All five remain in the mixer. Hover over the song display for the full title.

The build downloads a pinned [mediaremote-adapter](https://github.com/ungive/mediaremote-adapter/tree/v0.9.1) source archive and verifies its SHA-256 checksum before compiling the reader. It uses the system Perl interpreter and a private macOS interface that may change. Only metadata matching the selected app and process is accepted. No artwork is requested and no listening history is saved. Music can also supply a title through previously authorized Apple Events. The app displays the source when no matching title is available.

## Build and pair

Requirements are an Apple Silicon Mac, macOS 26 or later, Xcode Command Line Tools, [uv](https://docs.astral.sh/uv/getting-started/installation/), and an LSX II set up on the same trusted LAN. The interface is in Chinese. This source release targets the original LSX II. Other AirPlay devices, LSX II LT and multi-room groups are unsupported.

```bash
git clone https://github.com/wayne-shiguan/LSX-Deck.git
cd LSX-Deck
./build.sh
build/airenv/bin/python -I -B tools/configure.py
```

The build downloads pinned dependencies, signs locally and checks both archives after extraction. Unzip LSX Deck and optionally LSX Monitor into the same Applications folder. The apps are ad-hoc signed and have not been notarized. Launch only one copy.

The configuration tool looks for compatible Bonjour advertisements. Select the number, confirm the display name, then type `y` to save. If discovery fails, retry with `--manual` and enter the exact AirPlay name and LSX II Bonjour hostname. The private profile lives at `~/Library/Application Support/LSX Deck/speaker.json`. Restart Deck after changing it. No network identifiers are required in the build.

## Controls

1. Open a player, choose its channel and select LSX II as the destination. Switch it on. Wait for the AirPlay 2 indicator, then start playback at low volume.
2. The channel knob controls mix level. The fader controls the speaker. Both accept the scroll wheel. The upper-right switch stops all routing. The separate 全部声音 switch sends system audio while keeping explicitly local channels on local outputs.
3. The top row below the channels is Previous, Play/Pause and Next. Below it, click an empty heart to save a song, or click the filled heart to undo it. Neither action skips the track. The button stays disabled if the player's state or reverse action cannot be confirmed. The center display shows the target. The trash icon requests negative feedback and skips once the player confirms. A combined native dislike-and-skip command is issued once. Unsupported actions stay disabled. The trash button never removes files, playlist entries or favorites.
4. Controls follow the routed local player. When both clients are active, click the small display in the mixer to select one. NetEase Cloud Music relies on explicit Control menu entries. Music on macOS uses Apple Events and requires a readable track ID for feedback. Content restrictions, menu languages, client versions and unavailable feedback commands can limit support. Direct playback from an iPhone cannot be controlled here.
5. The three icons under speaker volume select 305, 380 and 520 ms of sender buffering. Move right if playback crackles. The right-hand level meter is an estimate. Neither readout measures actual sound in the room. LSX Monitor delays a selected window locally for continuous video review. For interactive editing or gaming, use a wired output.

## Fine timing and recovery

Scroll over the double scale between the meters to change the sender buffer by 5 ms per step. The upper pointer stays at the preset reference. The lower pointer moves left for earlier sound and right for later sound. Double-click to reset. A 25 fps frame spans eight steps. The 305 ms preset allows 0 to +75 ms, 380 allows −75 to +75 ms, and 520 allows −75 to 0 ms. Changing presets resets the offset. The video monitor follows the preset alone. Timing changes may cause a brief gap or skip. Live audio cannot be sent before it exists.

Short stalls can use the remaining buffer to catch up. After a longer failure the mixer keeps the tap and checks the original idle Wi-Fi speaker before resuming. It discards stale audio, tries at most three times with 1, 3 and 7 second delays and returns to the previous output if recovery fails. It respects manual stops, standby, other inputs, active players and uncertain ownership.

The green displays use vermilion fader and power caps. The alternate finish uses bright orange. Both retain original app icon colors.

## Permissions and testing

Local Network and System Audio Recording are used for routing. The optional NetEase controls use Accessibility, a broad macOS permission. The separate Music controls use Automation for Music. These are requested through 允许控制. Leave either disabled if you only want routing. The optional monitor uses the macOS window picker. No microphone, listening history, recording files or account tokens are required.

Run `./check.sh` after building. In a logged-in graphical session, `./check.sh --panel` also renders the interface and exercises its controls without playing music. Use `./check.sh --stress-meters` for 6,000 redraws and `build/airenv/bin/python -I -B checks/longplay.py --soak` for a simulated 48-hour timeline. If a local rebuild invalidates Accessibility access, remove the previous entry in System Settings and add the app you are using.

[MIT](../LICENSE) applies to original code. See [third-party notes](../THIRD_PARTY.md).
