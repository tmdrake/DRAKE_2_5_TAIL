# Drake 2.5 App

Simple Android controller for `TMDrake_2.5` (**0.3.2+5**). One screen: scan → pick a tail → modes (0–10 + **Equalizer** + **Police** + **Beat**) / color wheel / 16-band **K** / **SRC** inject / **BPM** + 22-bar IOI hist + Drive LEDs from BPM / Mic vs G / GAIN–AR. No **Resync** (that was 2.0 suit phase lock). Tail only for now; later maybe one app for tail + Head + paws.

This is **Flutter**, same as Drake 2.0 APP. `android/` is the Gradle project that builds the APK (`app/build.gradle.kts`). The BLE UI is Dart in `lib/`. Different package from Drake 2.0 (`com.tmdrake.drake_2_5_app`) — both APKs can be installed together.

Full context: [DEV.md](../DEV.md). BPM algorithm: [BPM.md](../BPM.md).

Speaks APP_INTERFACE **2.5.1** (v2.0-compatible) over BLE NUS. Drake 2.0 APP remains a fallback (it ignores `BHIST` / extra STAT tokens).

**BPM hist:** parses `BHIST` (22 × 0–255, 70–180). Gold bar = held tempo. Bars move before the number locks (`BPM:0` until Conf ≥ 28). **Beat** / **Drive LEDs from BPM** send `BEAT1` (pulse on lock; dim while unlocked). Mic vs G is the same EMA count as STAT `Mic` / `G` (wake when Mic > G); VU/inject use a different 0–1 excess.

This app is **tail only**. Suit BPM belongs in a later Drake Suit Build (maybe a repo merge). Not this APK.

```bash
cd app
flutter pub get
flutter run
```

Debug APK (this bench):

```powershell
& "C:\Users\drago\flutter\bin\flutter.bat" build apk --debug
& "C:\Users\drago\AppData\Local\Android\Sdk\platform-tools\adb.exe" install -r build\app\outputs\flutter-apk\app-debug.apk
```
