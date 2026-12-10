# Signed, notarized macOS release

Operational procedure for shipping a fork DMG. Grounded in the tree; steps that do not exist yet
are marked **missing**.

## 1. What CI produces today

`.github/workflows/build_macos.yml`, job `macos_universal`, `runs-on: macos-15`; triggers on
`pull_request`, `workflow_dispatch`, `workflow_call`.

- Qt: `buildscripts/ci/macos/install_qt.sh` downloads a **prebuilt Qt 6.10.2** archive
  (`Qt-6.10.2-macOS-10.15.7z`) from the `cbjeukendrup/musescore_build_qt` release into
  `$HOME/Qt/6.10.2/macos`. **No aqt, no Qt 6.11** in the tree.
- Deps: `buildscripts/ci/macos/download_dependencies.sh` unpacks `$HOME/musescore_deps_macos` from
  `cbjeukendrup/musescore_deps`.
- Build: `build.sh -n $BUILD_NUMBER` runs `ninja_build.sh -t installrelwithdebinfo` with
  `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"`, `MUSESCORE_INSTALL_DIR=../applebuild`,
  `MUSESCORE_BUILD_WEBSOCKET=ON`, `MUSESCORE_BUILD_VST_MODULE=ON`. Target **`MuseScoreStudio`**
  (`src/app/CMakeLists.txt:234`) has `OUTPUT_NAME mscore` (`:245`): product `applebuild/mscore.app`,
  binary `Contents/MacOS/mscore`.
- Package: `ci/macos/package.sh` → `buildscripts/packaging/macOS/package.sh` (`macdeployqt` + DMG).
  Signing enabled only when `MAC_SIGN_CERTIFICATE_ENCRYPT_SECRET` is non-empty (imports
  `mac_musescore.p12.enc` into a throwaway `build.keychain`). `notarize.sh` runs only when
  `DO_NOTARIZE=true` (build mode ≠ `devel`) and `APPLE_USERNAME`/`APPLE_PASSWORD` are set.

**Actual fork-PR result:** no secret, mode `devel` → `SIGN_ARGS` empty, script prints
`Skipping code signing`, `notarize.sh` not invoked. `build.artifacts/MuseScore-Realtime_<BUILD>_Mac_<ref>`
holds an **unsigned `mscore.app` in an unsigned DMG**: no Developer ID signature, no hardened
runtime, no ticket, no staple.

Two hardcoded strings block release: `packaging/macOS/package.sh` signs as
`Developer ID Application: MuseScore` (three places); `ci/macos/package.sh` names the DMG
`MuseScore-Studio-<version>.dmg` and the app `MuseScore 4.app`.

## 2. Signing prerequisites

- Apple **Developer ID Application** certificate (not Installer), exported as `.p12`, encrypted into
  `MAC_SIGN_CERTIFICATE_ENCRYPT_SECRET` / `MAC_SIGN_CERTIFICATE_PASSWORD`. Replace upstream's
  `APPLE_TEAM_ID: 6EPAF2X3PR` (`build_macos.yml:29`) with our Team ID; it is public, not a secret.
- Replace each `-s "Developer ID Application: MuseScore"` and
  `-sign-for-notarization=Developer ID Application: MuseScore` with our certificate CN.
- Hardened runtime is required: sign every nested Mach-O with `--options runtime --timestamp`,
  deepest first, then the bundle. `--deep` is **verification-only**; signing with `--deep` is
  unsupported and can miss nested code.

```
codesign --force --options runtime --timestamp \
  --entitlements buildscripts/packaging/macOS/entitlements.plist \
  -s "Developer ID Application: <Our Name> (<TEAMID>)" applebuild/mscore.app
codesign --verify --deep --strict --verbose=2 applebuild/mscore.app
```

- Entitlements in the bundle (`buildscripts/packaging/macOS/entitlements.plist`):
  `allow-dyld-environment-variables`, `disable-library-validation`, `device.audio-input`,
  `allow-unsigned-executable-memory`. The Quick Look `.appex` has its own
  `src/macos_integration/entitlements.plist` (app-sandbox, `get-task-allow` — **drop
  `get-task-allow` for release**).
- CoreMIDI needs **no entitlement** under hardened runtime. The 8766 WebSocket server needs **no
  entitlement** because the app is not App-Sandboxed; it would need
  `com.apple.security.network.server`/`.client` only if sandboxed.

## 3. Notarization

Credentials: app-specific password (`APPLE_USERNAME`, `APPLE_PASSWORD`, team id) or an App Store
Connect API key (`--key AuthKey.p8 --key-id "$APPLE_API_KEY_ID" --issuer "$APPLE_API_ISSUER"`; new
secrets — the workflow has no API-key path). `notarize.sh` already retries `notarytool submit --wait`
three times and staples the DMG; the `.app` is notarized and stapled inside `package.sh`.

```
ditto -c -k --keepParent applebuild/mscore.app applebuild/app-notarization.zip
xcrun notarytool submit applebuild/app-notarization.zip \
  --apple-id "$APPLE_USERNAME" --team-id "$APPLE_TEAM_ID" --password "$APPLE_PASSWORD" --wait
xcrun stapler staple applebuild/mscore.app && xcrun stapler validate applebuild/mscore.app
spctl -a -vvv -t exec applebuild/mscore.app
codesign -dv --verbose=4 applebuild/mscore.app
spctl -a -vvv -t install applebuild/<dmg>
```

Secrets: `MAC_SIGN_CERTIFICATE_ENCRYPT_SECRET`, `MAC_SIGN_CERTIFICATE_PASSWORD`, `APPLE_USERNAME`,
`APPLE_PASSWORD`; `APPLE_TEAM_ID` as env var.

## 4. Trademark boundary

`version.cmake` sets `MUSE_APP_NAME_HUMAN_READABLE="MuseScore Realtime"`,
`MUSE_APP_NAME_MACHINE_READABLE="MuseScoreRealtime"`, both `_COMPAT` to `MuseScoreRealtime`, and
`MUSE_APP_GUI_IDENTIFIER=org.musescore.MuseScoreRealtime`. That still presents the product as
MuseScore and claims the `org.musescore` namespace. A releasable build needs a name without
"MuseScore" (e.g. "Realtime Studio"), a bundle id under our own domain, and matching DMG/app names
in `ci/macos/package.sh`. The trademark and `org.musescore.*` identifiers belong to MuseScore
Limited; keep GPL/attribution notices, drop the branding.

GPL-3.0-only: shipping the binary obliges us to publish corresponding source for the exact tag and
keep release tag ↔ build one-to-one (`LICENSING.md`).

## 5. Deliberately not covered

- **Auto-update** — absent; a fork-signed bundle cannot use upstream's channel and must not poll it.
- **Linux/Windows** — Windows Authenticode and Linux packaging are out of scope.
- **MuseSounds / Muse Hub** — external install dependency. `src/app/main.cpp:119-121` pins the Qt
  app name to `MuseScore4Development`/`MuseScore4`, which Muse Hub/MuseSampler discovery key on;
  `MUSE_APP_NAME_MACHINE_READABLE_COMPAT` only feeds `MUSE_APP_NAME` (Windows exe), not macOS
  runtime. Renaming those strings needs a MuseSampler re-test and settings migration.
- **Bridge / `/roll/`** — `BridgeServer` and `_LivePerformance.mid` live on fork branches, not on
  `docs/fork-guide`; `/roll/` is still only specified in `SEAM-EXTENSIONS.md §5`. Verify only on a
  build cut from a branch that carries them.

## 6. Post-build verification

1. On a **clean user account**, mount the DMG and drag the app to `/Applications`.
2. Launch: no Gatekeeper prompt, no "damaged" dialog; `spctl -a -vvv -t exec` reports `accepted`,
   `source=Notarized Developer ID`.
3. `codesign -dv --verbose=4` shows `Authority=Developer ID Application: <Our Name>`,
   `flags=0x10000(runtime)`, and `Timestamp=`.
4. Play MIDI in: notes appear, keyboard highlights, no audio-input crash.
5. Ableton Link: the app appears as a peer in another Link session; tempo/phase follow.
6. Bridge: `hello` to `ws://127.0.0.1:8766` with the token from
   `~/Library/Application Support/.../bridge-token`; confirm `hello` + `score`.
7. `GET http://127.0.0.1:8766/roll/` serves the UI bundle.
8. Record, stop, export: `<score>_LivePerformance.mid` appears and re-imports with the same notes.
9. `shasum -a 256` the DMG; record it next to the source tag.
