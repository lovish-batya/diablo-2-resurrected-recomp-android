# D2R Mobile for Android

An Android-only continuation of the Android line of [jhaizhou-ops/d2r-mobile](https://github.com/jhaizhou-ops/d2r-mobile), based on its 2.3.8 release. This fork packages an Android app for the Nintendo Switch release of Diablo II: Resurrected with Reign of the Warlock. The engine, graphics layer, touch controls and most gameplay work come from the upstream project and its contributors; this fork focuses on Android packaging and on-device setup.

The app prepares the game locally from files you provide. **The APK and this repository contain no game content.** You need your own `prod.keys` and base and update `.nsp` files. This is an independent project and is not affiliated with or endorsed by Blizzard Entertainment or Nintendo.

## Release 0.3.0

[Download the APK and read the release notes](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases/tag/v0.3.0). The app prepares the game on the phone: select your keys and game files, then tap **Prepare the game**. See the [Android setup guide](docs/ANDROID.md) for requirements and instructions.

This release targets ARM64 devices running Android 12 or later with Vulkan 1.1, and Switch game versions 1.0.34.0 and 1.0.35.0. Upgrade, setup and selected touch/gamepad settings were checked on a Retroid Pocket Flip 2 running Android 13. Android 15/16 and devices with 16 KiB memory pages have not been tested; see the release notes for known limitations.

The setup screen and Custom settings have been redesigned. Some upgrades require preparing the game again; keep your original files and saves. The original camera and upscaler are used; experimental FSR and sharpening controls are hidden.

## Project information

- [Android setup guide](docs/ANDROID.md)
- [Third-party notices](NOTICE)
- [Upstream project](https://github.com/jhaizhou-ops/d2r-mobile)
