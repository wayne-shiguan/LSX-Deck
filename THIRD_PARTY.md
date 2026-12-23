# Dependencies and acknowledgements

The [MIT license](LICENSE) covers the original code here. The Git repository contains source code and generated interface previews. The compiled apps, Python distribution, vendor logos and package archives are not included.

- [pyatv](https://github.com/postlund/pyatv) 0.18.0 provides the AirPlay 2 transport components under its [MIT license](https://github.com/postlund/pyatv/blob/master/LICENSE.md). This project imports internal modules. Keep the pinned version until the transport tests have been repeated.
- The build uses [uv](https://github.com/astral-sh/uv), a managed [CPython](https://docs.python.org/3/license.html) runtime and the Python packages in [requirements-lock.txt](requirements-lock.txt). Each dependency retains its license. Review all notices before distributing a packaged build.
- [mediaremote-adapter v0.9.1](https://github.com/ungive/mediaremote-adapter/tree/v0.9.1) supplies read-only system Now Playing metadata under its [BSD 3-Clause license](https://github.com/ungive/mediaremote-adapter/blob/v0.9.1/LICENSE). The build verifies the source archive checksum, compiles the reader, and includes the wrapper and copyright notice in `Contents/Resources/NowPlaying`. It relies on a private macOS interface. System updates may affect availability. Player control does not use that interface.
- The native UI uses AppKit and system symbols from macOS. Installed application icons come from the local Mac at runtime. The documentation uses simulated controls and levels. All third-party names and trademarks belong to their owners.

The audio implementation uses [Core Audio process taps](https://developer.apple.com/documentation/coreaudio/capturing-system-audio-with-core-audio-taps). The optional viewing window uses [ScreenCaptureKit](https://developer.apple.com/documentation/screencapturekit).

Prior work consulted includes [Nyx Refrain](https://github.com/Martyrer/Nyx-Refrain), [Preroll](https://github.com/ksha23/preroll), [pykefcontrol](https://github.com/N0ciple/pykefcontrol) and [homebridge-kef](https://github.com/jhnvz/homebridge-kef). The compact mixer design takes inspiration from the [TX–6](https://teenage.engineering/products/tx-6) and [LiveTrak L6](https://zoomcorp.com/en/us/digital-mixer-multi-track-recorders/digital-mixer-recorder/livetrak-l6/).

This independent project is not affiliated with KEF, Apple, NetEase, or the makers of the products above.
