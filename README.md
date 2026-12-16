# D2R Mobile for Android

An Android-only continuation of the Android line of [jhaizhou-ops/d2r-mobile](https://github.com/jhaizhou-ops/d2r-mobile), based on its 2.3.8 release. This fork packages an Android app for the Nintendo Switch release of Diablo II: Resurrected with Reign of the Warlock. The engine, graphics layer, touch controls and most gameplay work come from the upstream project and its contributors; this fork focuses on Android packaging and on-device setup.

The app prepares the game locally from files you provide. **The APK and this repository contain no game content.** You need your own `prod.keys` and base and update `.nsp` files. This is an independent project and is not affiliated with or endorsed by Blizzard Entertainment or Nintendo.

## Android setup

The [0.3.1 release](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases/tag/v0.3.1) updates the Android setup documentation. It reuses the unchanged 0.3.0 APK; no new app build is included. The app prepares the game on the phone from files you provide.

For setup, use an ARM64 device running Android 12 or later with Vulkan 1.1, your own Switch `prod.keys` and base/update `.nsp` files (version 1.0.34.0 or 1.0.35.0), and sufficient free storage. Install the APK, select your keys and game folder in the app, review its storage estimate, then tap **Prepare the game**. The estimate is twice the selected package sizes plus 9 GiB and 64 MiB; actual needs can be higher. Back up saves before updating or reinstalling.

The app build included in v0.3.1 is still version 0.3.0 internally. Its upgrade, setup and selected touch/gamepad settings were checked on a Retroid Pocket Flip 2 running Android 13. Android 15/16 and devices with 16 KiB memory pages have not been tested. See the [Android setup guide](docs/ANDROID.md) for the full instructions, limitations and recovery steps.

## Project information

- [Android setup guide](docs/ANDROID.md)
- [Third-party notices](NOTICE)
- [Upstream project](https://github.com/jhaizhou-ops/d2r-mobile)
