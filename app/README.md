# Drake 2.5 App

Simple Android controller for `TMDrake_2.5`. One screen: scan → pick a tail → modes (0–10 + **Equalizer** + **Police**) / color wheel / 16-band **K** / **SRC** inject / mic GAIN–AR. No **Resync** (that was 2.0 suit phase lock). Tail only for now; later maybe one app for tail + Head + paws.

This is **Flutter**, same as Drake 2.0 APP. `android/` is the Gradle project that builds the APK (`app/build.gradle.kts`). The BLE UI is Dart in `lib/`. Different package from Drake 2.0 (`com.tmdrake.drake_2_5_app`) — both APKs can be installed together.

Full context: [DEV.md](../DEV.md).

Speaks APP_INTERFACE v2.0 over BLE NUS. Drake 2.0 APP remains a fallback.

```bash
cd app
flutter pub get
flutter run
```
