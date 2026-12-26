# Fox's Woodland Friends for Android (early test, v0.5.2-android1)

An Android build of the game. The game code is the same C code that runs on the
player (`apps/plugins/woodland`, `apps/plugins/fwf_*`, `apps/woodland_tools`). It
runs on a small stand-in for the Rockbox plugin API (`shim/`), drawn with SDL2
into a 128x160 screen with an on-screen D-pad and OK button.

Licence: GPL v2 or later, like the rest of this repository. SDL2 (zlib licence)
is not included.

## Build

You need the Android SDK, NDK 27.2.12479018, JDK 17 and Gradle 8.

1. Download SDL2 2.30.10 and unpack it as `android-port/vendor/SDL2-2.30.10`.
2. Link it: `ln -s ../../../vendor/SDL2-2.30.10 android-port/proj/app/jni/SDL`
3. Create `android-port/proj/local.properties` with `sdk.dir=/path/to/android/sdk`.
4. In `android-port/proj` run `gradle assembleRelease`.

For a signed release, put a `keystore.properties` (keys `storeFile`, `storePassword`,
`keyAlias`, `keyPassword`) in the directory you run from, or point
`FWF_KEYSTORE_PROPERTIES` at it. Without one the APK is unsigned.

New arcade games need a line in `proj/app/jni/src/Android.mk` as well as in
`apps/plugins/woodland/arcade.c`.
