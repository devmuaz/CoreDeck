## Unreleased

- List installed system images first, scroll to newly installed images, and keep the list visible after a removal
- Show the correct progress and result when uninstalling a system image (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#86](https://github.com/devmuaz/CoreDeck/issues/86))
- Show formatted release notes in the update window with clickable links, highlighted notices, and clearer lists

## [v0.18.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.18.0) — 2026-12-13

- Introduce Sparkle for in-app updates on macOS. Choose **Restart to Update** in the menu bar when an update is ready. To opt out, turn off **App Updates** in General settings

## [v0.17.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.17.0) — 2026-12-09

- Ask before closing with a running AVD by default. In Settings under General, you can also choose immediate exit or closing to the system tray. On macOS, the tray icon follows the menu bar’s colors and the Dock running indicator disappears until you reopen the window (thanks [@NeoNyaa](https://github.com/NeoNyaa), [#81](https://github.com/devmuaz/CoreDeck/issues/81))
- Ask for confirmation before Wipe & Run erases an AVD's user data (thanks [@NeoNyaa](https://github.com/NeoNyaa), [#82](https://github.com/devmuaz/CoreDeck/issues/82))
- Always ask for confirmation before deleting an AVD
- Redesign the Settings window
- Offer Eclipse Temurin as a Java download option alongside Oracle JDK in Settings and setup (thanks [@NeoNyaa](https://github.com/NeoNyaa), [#80](https://github.com/devmuaz/CoreDeck/issues/80))
- Show the CoreDeck icon in the About dialog
- Document CoreDeck’s project scope and out-of-scope proposals in the README (thanks [@NeoNyaa](https://github.com/NeoNyaa), [#78](https://github.com/devmuaz/CoreDeck/issues/78))
- Add Zed debug profiles for CoreDeck and its tests
- Update Dear ImGui to v1.93.2 WIP (docking) and sentry-native to 0.17.7

## [v0.16.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.16.2) — 2026-12-05

- Warn when the JDK on an x86-64 computer is missing the November 2026 Java security update. Health Check, the main-window banner, Preferences, Java, and the setup wizard name the fixed build, such as JDK 21.0.13.1, and offer the Java download page. Apple Silicon and other ARM64 computers stay quiet. The tools still run

## [v0.16.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.16.1) — 2026-11-21

- Add a Devices menu that lists USB devices, then Wi-Fi devices, then emulators, using the same names as the device list in Android Debug Bridge. An online device shows the same green status dot as that list. Choosing a device selects it for Android Debug Bridge
- Browse the packages installed on a device when uninstalling, and filter the list, instead of typing the package name
- File pickers use the system open and save dialogs. Choosing a folder returns that folder
- On Linux, look in `share/coredeck/assets` when the assets are not beside the binary
- The Third-party row in About opens the notices file on GitHub

## [v0.16.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.16.0) — 2026-11-08

- Replace the application icon on macOS, Windows, and Linux
- Update the longer summary used by the installer and the README

## [v0.15.1-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.15.1-beta.1) — 2026-11-08

- Replace the application icon on macOS, Windows, and Linux, including the Linux window icon
- Ship a Linux desktop file and menu icons named `com.devmuaz.coredeck`, and set the window class to the same id so the running window groups with that menu entry
- Update the short description shown in About CoreDeck

## [v0.15.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.15.0) — 2026-11-05

- Add Android Debug Bridge (Tools, Android Debug Bridge (ADB)) so a phone, tablet, or emulator can be used through the official `adb` in platform-tools, without Android Studio. A missing `adb` offers to install platform-tools, and Health Check reports the `adb` version
- Watch USB, Wi-Fi, and emulator devices come and go. Each device keeps its own logcat, shell, packages, and connections. The label is the model name, or the AVD name for an emulator
- Stream logcat with a priority and a buffer filter, search, and auto-scroll. Clear Device wipes Android's log buffers and leaves the lines already captured
- Run one shell command at a time. Commands that exit 0 are saved for that device, newest first, up to 64, and loaded again when the workspace opens
- Install an APK, with replace, downgrade, and grant-permissions options, uninstall a package with an option to keep its data, and push or pull a file
- Forward and reverse ports. The list reloads when the workspace opens, the selected device changes, or a device connects or disconnects. Local is the computer and Remote is the device. The routes stay with `adb`
- Manage Wireless Devices sits beside the device list and saves addresses for the whole app, so a phone can be reconnected after it has disconnected. Connect over Wi-Fi switches the selected USB phone to a wireless connection, and the port field starts at 5555. A command that is still running stays in the status bar when the window closes
- Fix Create AVD so a landscape device profile, such as a TV, starts in landscape. The initial orientation follows the panel width and height (thanks [@hammadbawara](https://github.com/hammadbawara), [#67](https://github.com/devmuaz/CoreDeck/issues/67))

## [v0.14.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.14.2) — 2026-10-30

- Add a Preferences, General option to include beta releases when checking for updates. It is off by default. When it is on, a newer beta is offered, and Download opens that release on GitHub. A stable release still opens coredeck.dev
- Health Check accepts a prerelease `sdkmanager` version, such as `19.0-alpha01`, instead of treating that line as a missing JDK (thanks [@bondarenkod](https://github.com/bondarenkod), [#63](https://github.com/devmuaz/CoreDeck/issues/63))
- Fix the suggested signed JAR path on Windows so a path written with forward slashes keeps those slashes
- Update Dear ImGui to v1.93.0 (docking), GLFW to 3.5.1, sentry-native to 0.17.4, reflect-cpp to 0.26.2, and Catch2 to v3.16.1

## [v0.14.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.14.1) — 2026-10-24

- Add Java Jar Signer (Tools, Java Jar Signer) so a JAR archive, including an Android App Bundle, can be verified and signed with the JDK's `jarsigner`. Signing writes a new file and leaves the original unchanged
- A private-key entry in Java Keytool can be opened in Java Jar Signer as well as APK Signer
- Create AVD shows a loading card while its options are prepared (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#43](https://github.com/devmuaz/CoreDeck/issues/43))
- Install System Image shows one status at a time, such as loading, installing, or already installed
- Creating an AVD updates RAM, storage, graphics, the skin, the display name, and the hardware keyboard in place, instead of adding a second copy of each setting
- Fix AVD logs on Windows so auto-scroll follows new lines
- Install on Arch Linux from the AUR package `coredeck-bin` (thanks [@RaafatTurki](https://github.com/RaafatTurki), [#53](https://github.com/devmuaz/CoreDeck/issues/53))
- The macOS disk image window has an updated background, with the app and Applications icons centered

## [v0.14.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.14.0) — 2026-10-16

- Add Java Keytool (Tools, Java Keytool) so a keystore can be created and inspected with the JDK's `keytool`, without Android Studio
- Create a PKCS12, JKS, or JCEKS keystore, and pick the file extension separately (`.jks`, `.keystore`, `.p12`, `.pfx`, or `.jceks`). Templates fill the Flutter upload, Android release, and Android debug recipes, and leave the passwords empty
- Inspect shows the store type, entries, certificate details, and SHA fingerprints. A private-key entry can be opened in APK Signer
- APK Signer accepts those keystore files and passes the detected store type to `apksigner`. Each report shows the v1, v2, v3, v3.1, and v4 schemes, and the status sits under the reports
- Close an open tool workspace from the menu bar with Close Workspace

## [v0.14.0-beta.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.14.0-beta.2) — 2026-10-16

- Add Java Keytool (Tools, Java Keytool) so a keystore can be created and inspected with the JDK's `keytool`, without Android Studio
- Create a PKCS12, JKS, or JCEKS keystore, and pick the file extension separately (`.jks`, `.keystore`, `.p12`, `.pfx`, or `.jceks`). Templates fill the Flutter upload, Android release, and Android debug recipes, and leave the passwords empty
- Inspect shows the store type, entries, certificate details, and SHA fingerprints. A private-key entry can be opened in APK Signer
- APK Signer accepts those keystore files and passes the detected store type to `apksigner`. Each report shows the v1, v2, v3, v3.1, and v4 schemes, and the status sits under the reports
- Close an open tool workspace from the menu bar with Close Workspace

## [v0.14.0-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.14.0-beta.1) — 2026-10-15

- Add APK Signer (Tools, APK Signer) so a package can be verified and signed with the official `apksigner` and `zipalign`, without Android Studio. Signing writes a new APK and leaves the original unchanged. Use an existing keystore
- Health Check now requires `aapt2`, `zipalign`, and `apksigner` from build-tools. A missing `apksigner` offers to install them
- Add a Preferences, General option to check for updates when CoreDeck starts. It is on by default, and Help, Check for Updates still works when it is off
- Fix log search so a regular expression that matches an empty string, such as `^`, is ignored instead of counting as a match on every line

## [v0.13.3](https://github.com/devmuaz/CoreDeck/releases/tag/v0.13.3) — 2026-10-09

- Fix language selection on Windows. Choosing French, German, or Chinese in Preferences stayed in English because libintl never saw the change

## [v0.13.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.13.2) — 2026-10-09

- Fix Windows startup after install. The installer and zip omitted `intl-8.dll` (and the iconv and charset DLLs it loads), so Windows reported that `intl-8.dll` was not found (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#54](https://github.com/devmuaz/CoreDeck/issues/54))

## [v0.13.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.13.1) — 2026-10-04

- Show a spinner on busy actions and keep the window responsive while work runs
- Refreshing the AVD list, and applying or discovering a JDK or Android SDK path, runs in the background now
- Fix the update check so a beta build is offered its matching stable release, such as `v0.14.0` after `v0.14.0-beta.1`

## [v0.13.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.13.0) — 2026-09-29

- Translate the interface. Preferences, General can follow the system language or stay on English, French, German, Simplified Chinese, or Traditional Chinese. Chinese, Japanese, and Korean text uses the bundled Noto Sans CJK font (thanks [@xqyveteyio](https://github.com/xqyveteyio), [#51](https://github.com/devmuaz/CoreDeck/issues/51))
- Add a translation issue template, and a `tools/update_translations.sh` step for refreshing the catalogs after new interface text
- Keep the first-run flag, SDK path, JDK path, and recent APKs in `settings.json`, and remove the old separate files
- Fix the output log so it keeps following new lines
- Enable the hardware keyboard on a new AVD so the emulator navigation buttons appear, and select a phone when creating one
- Publish Linux checksums with a release and send them to the Homebrew tap along with the macOS ones

## [v0.12.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.12.0) — 2026-09-28

- Add compatibility support for JDK 27
- SDK setup is now a few cards. It asks you to pick a JDK first, recommends JDK 21, and finds other installed JDKs on your machine
- Install progress shows the package name, and a failed license check explains why
- The folder picker opens even if the path you typed is not there yet
- Health Check can install the Android build-tools the APK Analyzer needs. New SDK installs include them
- Preferences, Java lists the JDKs on this computer. Choosing one applies right away
- Hints, warnings, and errors share one status style. An empty AVD list and a failed APK section show a notice, and the APK notice opens Health Check

## [v0.11.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.11.0) — 2026-09-27

- Add a light theme, and an Appearance setting in Preferences, General to follow the system, stay dark, or stay light
- Follow the system appearance on macOS, Windows, and Linux, and match the window frame on macOS and Windows
- Tune status colors, buttons, banners, and the Storage Overview bar for the light background. The dark theme is unchanged

## [v0.10.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.1) — 2026-09-26

- Publish a signed and notarized Intel macOS build, `coredeck-darwin-x86-64.dmg`, alongside the Apple Silicon DMG

## [v0.10.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0) — 2026-09-25

- Add a Health Check (Tools, Health Check...) that reviews the Android SDK, emulator, platform-tools, command-line tools, JDK 17 or newer, SDK licenses, installed system images, and free disk space, with a fix action for each problem
- Replace the separate setup banners with one warning bar, and accept SDK licenses from the Health Check
- Add APK Analyzer (Tools, APK Analyzer) so a package can be opened, compared, and inspected with the official `apkanalyzer`, without Android Studio
- Offer to download the command-line tools into an existing SDK when the emulator is already installed but `avdmanager` and `sdkmanager` are missing (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#42](https://github.com/devmuaz/CoreDeck/issues/42))
- Show whether a system image uses 4 KB or 16 KB pages, and keep `avdmanager` errors out of the Create AVD device list (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#46](https://github.com/devmuaz/CoreDeck/issues/46), [#44](https://github.com/devmuaz/CoreDeck/issues/44))
- Support cmdline-tools 23 package ids, license checks, and install progress, and notice when `avdmanager`, `sdkmanager`, or `apkanalyzer` is removed or restored without restarting

## [v0.10.0-beta.5](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0-beta.5) — 2026-09-25

- Add APK Analyzer (Tools, APK Analyzer) that reads a package with the official `apkanalyzer` from the command-line tools, without Android Studio. Open an APK from the file picker or by dropping it on the window, and reopen recent APKs
- Show package name, version name, version code, APK size, download size, and whether the package is debuggable, then a file table sorted by download size with raw size, share of download size, compression, and zip alignment
- Compare the open APK with a previous one, with the comparison status beside the file count
- Re-check `avdmanager`, `sdkmanager`, and `apkanalyzer` while the app is running, so removing or restoring one updates the Health Check and APK Analyzer without a restart. A missing `sdkmanager` offers to install the command-line tools instead of asking to configure Java, and a missing `apkanalyzer` is reported the same way
- List AVDs with `avdmanager` and ignore its error and warning lines, so a broken `devices.xml` no longer shows up as an AVD name

## [v0.10.0-beta.4](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0-beta.4) — 2026-09-23

- Add a Health Check (Tools, Health Check...) that reports the Android SDK location, emulator, platform-tools, command-line tools, JDK 17 or newer, whether those tools actually start, SDK licenses, installed system images, and free disk space, with a fix action on each problem
- Replace the separate missing-SDK, missing command-line tools, and old-Java banners with one warning bar that also appears when SDK licenses are not accepted, and opens the Health Check
- Accept SDK licenses in their own window above the Health Check; agreeing, canceling, or closing it returns to the check and runs it again
- Move Storage Overview to the Tools menu, and add icons to the menu bar
- Make **Use Selected Device** and **Use Selected Skin** the green confirm button

## [v0.10.0-beta.3](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0-beta.3) — 2026-09-22

- Keep `avdmanager` error and warning lines out of the Create AVD device list, so a system image whose `devices.xml` cannot be loaded no longer becomes the selected device, AVD name, and display name. Profiles that did load stay selectable, with a note when some definitions were skipped (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#44](https://github.com/devmuaz/CoreDeck/issues/44))
- Treat cmdline-tools 23's "`--licenses` is no longer needed" result as all licenses accepted, so Install System Image no longer fails with "Could not query license state"
- Show download and unzip progress while installing a system image or bootstrapping SDK packages with cmdline-tools 23, instead of leaving the bar at 0% on "Starting download..."

## [v0.10.0-beta.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0-beta.2) — 2026-09-22

- Show whether a system image uses 4 KB or 16 KB pages in the install picker and on the Create AVD image button, so matching API rows are distinguishable (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#46](https://github.com/devmuaz/CoreDeck/issues/46))

## [v0.10.0-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.10.0-beta.1) — 2026-09-21

- Offer to download `avdmanager` and `sdkmanager` into an existing SDK when the emulator is already installed but those command-line tools are missing, from a main-window banner and from Create New AVD (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#42](https://github.com/devmuaz/CoreDeck/issues/42))
- Read system image package ids from both legacy `sdkmanager` output (`system-images;android-35;google_apis;x86_64`) and cmdline-tools 23 (`system-images/android-35/google_apis/x86_64`), while still passing the semicolon id to `avdmanager` and older `sdkmanager`

## [v0.9.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.9.2) — 2026-09-21

- Update Dear ImGui to v1.92.9b (docking), GLFW to 3.5.1, sentry-native to 0.16.6, reflect-cpp to 0.25.0, and Catch2 to v3.16.0

## [v0.9.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.9.1) — 2026-09-17

- Reorder the Create AVD dialog so users pick System Image and Device before AVD Name and Display Name (thanks [@flysoftsystems](https://github.com/flysoftsystems), [#35](https://github.com/devmuaz/CoreDeck/issues/35))

## [v0.9.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.9.0) — 2026-09-07

- Add an in-app Android SDK installer so CoreDeck can set up Google's official command-line tools, `platform-tools`, and the emulator without Android Studio (thanks [@sjoerdev](https://github.com/sjoerdev), [#28](https://github.com/devmuaz/CoreDeck/issues/28))
- Extend the onboarding wizard and the missing-SDK banner with an **Install SDK...** flow that downloads a pinned command-line tools archive, verifies its SHA-256, extracts it, accepts licenses, and installs the required packages with progress and cancel support
- Keep the installed SDK self-contained: CoreDeck remembers the chosen path for itself and does not modify `PATH`, `ANDROID_HOME`, or `JAVA_HOME`
- Add unit and opt-in network tests for the bootstrap pipeline, plus a monthly CI check that verifies the pinned command-line tools archives still resolve

## [v0.9.0-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.9.0-beta.1) — 2026-08-02

- Add an in-app Android SDK installer so CoreDeck can set up Google's official command-line tools, `platform-tools`, and the emulator without Android Studio (thanks [@sjoerdev](https://github.com/sjoerdev), [#28](https://github.com/devmuaz/CoreDeck/issues/28))
- Extend the onboarding wizard and the missing-SDK banner with an **Install SDK...** flow that downloads a pinned command-line tools archive, verifies its SHA-256, extracts it, accepts licenses, and installs the required packages with progress and cancel support
- Keep the installed SDK self-contained: CoreDeck remembers the chosen path for itself and does not modify `PATH`, `ANDROID_HOME`, or `JAVA_HOME`
- Add unit and opt-in network tests for the bootstrap pipeline, plus a monthly CI check that verifies the pinned command-line tools archives still resolve

## [v0.8.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.8.0) — 2026-07-27

- Add JDK configuration so `avdmanager` and `sdkmanager` can run with a specific JDK 17+ when the system default is older, including auto-detection, a Preferences, Java (JDK) section, and a warning banner for incompatible Java version (thanks [@kangaroo1122](https://github.com/kangaroo1122), [#29](https://github.com/devmuaz/CoreDeck/issues/29))
- Fix live resource usage CPU always showing 0% on Windows by aggregating stats across the emulator process tree (thanks [@sjoerdev](https://github.com/sjoerdev), [#27](https://github.com/devmuaz/CoreDeck/issues/27))
- Fix live resource usage CPU reading above 100% by normalizing against logical core count so the Details panel shows 0–100% of total system capacity

## [v0.8.0-beta.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.8.0-beta.2) — 2026-07-27

- Add JDK configuration so `avdmanager` and `sdkmanager` can run with a specific JDK 17+ when the system default is older, including auto-detection, a Preferences, Java (JDK) section, and a warning banner for incompatible Java version (thanks [@kangaroo1122](https://github.com/kangaroo1122), [#29](https://github.com/devmuaz/CoreDeck/issues/29))

## [v0.8.0-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.8.0-beta.1) — 2026-06-02

- Fix live resource usage CPU always showing 0% on Windows by aggregating stats across the emulator process tree (thanks [@sjoerdev](https://github.com/sjoerdev), [#27](https://github.com/devmuaz/CoreDeck/issues/27))
- Fix live resource usage CPU reading above 100% by normalizing against logical core count so the Details panel shows 0–100% of total system capacity

## [v0.7.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.7.0) — 2026-05-21

- Add 30+ new emulator option flags and merge saved configs with defaults so new options surface without losing user state
- Make popup windows movable
- Make Sentry crash reporting opt-in via a new preference
- Add a custom `SubtitledCheckbox` widget to replace ImGui's default checkboxes

## [v0.7.0-beta.6](https://github.com/devmuaz/CoreDeck/releases/tag/v0.7.0-beta.6) — 2026-05-19

- Replace the View menu checkboxes with Show/Hide text toggles for the AVD List, Options, Details, and Output Log panels
- Replace the modal close button with a rounded red-tinted custom render
- Add `MenuStyle`/`ComboStyle` RAII helpers plus `RoundedMenuItem`, `RoundedBeginMenu`, and `RoundedSelectable` widgets, and map `-camera-back`/`-front` values to human-readable labels
- Fix VS Build Tools detection in VSCode build tasks ([#26](https://github.com/devmuaz/CoreDeck/issues/26))
- Fix HiDPI borders, table overflow, toolbar button shapes, and Windows UTF-8 glyphs, and polish the storage breakdown bar ([#23](https://github.com/devmuaz/CoreDeck/issues/23))
- Make editor configs cross-platform on Ninja and document the dev setup in the README

## [v0.7.0-beta.5](https://github.com/devmuaz/CoreDeck/releases/tag/v0.7.0-beta.5) — 2026-05-14

- Fix HiDPI text overflowing buttons and sub-windows by removing duplicate font scaling (thanks [@sjoerdev](https://github.com/sjoerdev), [#23](https://github.com/devmuaz/CoreDeck/issues/23))
- Switch hardcoded pixel widths and heights throughout the UI to text-derived units so dialogs, sub-panels, buttons, and table columns now scale with the font on high-DPI displays

## [v0.7.0-beta.3](https://github.com/devmuaz/CoreDeck/releases/tag/v0.7.0-beta.3) — 2026-05-14

- Add HiDPI monitor support so the UI scales correctly on high-DPI Windows displays at 100%, 125%, 150%, and 200% (thanks [@sjoerdev](https://github.com/sjoerdev), [#23](https://github.com/devmuaz/CoreDeck/issues/23))
- Add live resource usage section in the AVD Details window for running emulators, including CPU, memory, and disk I/O history
- Show full release notes inside the in-app update modal
- Fix emulator processes not being killed cleanly on app exit
- Fix Windows build failure caused by `psapi.h` being included without `windows.h` and an undefined `socket_t` alias in the emulator console
- Add project-wide `.clang-tidy` configuration and conform existing code to its rules
- Add initial VSCode and CMake integration configuration files

## [v0.6.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.6.0) — 2026-05-07

- Add skin management with a dedicated picker window for browsing, previewing, and assigning device skins from the SDK or custom paths
- Add log filtering to the AVD logs window with case-sensitive and regex search modes plus result navigation
- Expand preferences with theme controls and broader app settings
- Add unit tests covering the log filter and skin modules
- Add `.clang-tidy` with project-wide naming conventions and a curated check set
- Other minor bug fixes and improvements

## [v0.5.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.5.0) — 2026-05-04

- Ship macOS as a notarized `.dmg` with a drag-to-Applications window layout and a Retina-ready background image
- Add SHA256 checksums alongside every release artifact for download verification
- Sign nested Mach-O components (including `crashpad_handler`) explicitly during macOS packaging, replacing the deprecated `--deep` flag
- Surface Apple's full notarization log in CI when notarization fails
- Cache compilation across releases via `ccache` on Linux and macOS to shorten release times
- Wire release tags through to the embedded version string via a new `COREDECK_VERSION_OVERRIDE` CMake option

## [v0.4.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.4.0) — 2026-05-03

- Redesign AVD creation around dedicated device profile and system image picker dialogs with search, category filters, and table-based selection
- Redesign storage overview into a statistics-focused view with summary cards, a visual usage breakdown, and async size calculation
- Show more readable AVD and emulator details, including friendly GPU, screen, network, acceleration, and SELinux option labels
- Parse and display richer system image metadata for AVDs, including Google APIs, Google Play, 16 KB page size support, variants, and tags
- Improve system image management by moving image removal into the image picker and refreshing image state after install or uninstall
- Improve Windows emulator stop detection by tracking the emulator console port instead of relying only on the launcher process

## [v0.3.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.3.0) — 2026-04-29

- Add opt-in Sentry crash reporting via `sentry-native` with a `CrashReporter` facade so the SDK is fully isolated from the rest of the codebase
- Refactor `main.cpp` to delegate the full GLFW/ImGui lifecycle to `Application`, with RAII teardown and platform error handling
- Fix Windows title bar icon, Task Manager description, and em dash rendering in version info and the About dialog (thanks [@maramadany](https://github.com/maramadany))
- Fix Windows `.bat` handling, console flashes, and SDK license acceptance (thanks [@maramadany](https://github.com/maramadany))
- Fix emulator stop hang and orphaned `qemu` processes on shutdown (thanks [@maramadany](https://github.com/maramadany))
- Add `tools/audit_pch.sh` script to audit `pch.h` against actual header usage across the codebase

## [v0.2.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.2.0) — 2026-04-25

- Add device-type icons to the AVD list
- Auto-fill Name and Display Name in the Create AVD dialog from the selected device profile and system image
- Replace the runtime `curl` binary dependency with libcurl on macOS/Linux and WinHTTP on Windows (thanks [@maramadany](https://github.com/maramadany))
- Reduce idle CPU usage by replacing `glfwPollEvents` with focus-aware `glfwWaitEventsTimeout` (thanks [@maramadany](https://github.com/maramadany))
- Fix Create AVD button when no AVDs exist (thanks [@maramadany](https://github.com/maramadany))
- Fix blank AVD names by falling back to the internal AVD name when `avd.ini.displayname` is missing (thanks [@maramadany](https://github.com/maramadany))
- Fix Create AVD dialog layout and disabled-button states
- Fix font path resolution to be relative to the executable rather than the working directory (thanks [@maramadany](https://github.com/maramadany))
- Update README

## [v0.1.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.1.0) — 2026-04-22

- Fix crash when launching an AVD after a previous run of the same AVD

## [v0.1.0-beta.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.1.0-beta.1) — 2026-04-21

- Add Catch2 unit test suite with 35 tests covering utilities, paths, log buffer, and version check
- Add CI test step that runs the suite on Windows, macOS, Linux x86-64, and Linux ARM64 on every PR
- Fix log buffer FIFO eviction that was dropping newest entries instead of oldest
- Fix update check to correctly notify pre-release users when the matching stable release ships
- Auto-detect pre-release tags in the release workflow so betas are not marked as the latest stable

## [v0.0.8](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.8) — 2026-04-19

- Add system image install and uninstall via sdkmanager
- Add storage overview with per-AVD disk usage and async wipe user data
- Add auto and manual update check via GitHub API
- Add app settings persistence and preferences UI
- Add CONTRIBUTING.md with branching model and PR guidelines
- Refactor system image handling into its own core module
- Update README with features, preview screenshots, build dependencies, and contributing section

## [v0.0.7](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.7) — 2026-04-16

- Add Linux ARM64 build support
- Update artifact naming to platform-arch convention (`darwin-arm64`, `linux-x86-64`, `windows-x86-64`)

## [v0.0.6](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.6) — 2026-04-16

- Add Create AVD feature with system image, device profile, RAM, and GPU mode selection
- Add onboarding wizard with SDK setup, file picker, and validation
- Add menu bar, About dialog, and AVD delete with confirmation
- Refactor source into core/gui layers with Context-based window architecture
- Refactor create, delete, and about windows to modal window type with input validation
- Compile tinyfiledialogs as a separate static library to fix Windows build
- Fix GCC 13 build errors on Linux (missing `<algorithm>`, `constexpr std::string`)
- Enable cross-platform CI for build and release workflows
- Fix Windows title bar icon and install platform-specific icons per OS

## [v0.0.5](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.5) — 2026-04-12

- Fix Windows app icon in resources
- Fix Windows app details metadata

## [v0.0.4](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.4) — 2026-04-11

- Add error message box when GLFW or ImGui fail to initialize on Windows

## [v0.0.3](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.3) — 2026-04-11

- Fix Windows icon display
- Add installer shortcuts
- Improve CI workflows

## [v0.0.2](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.2) — 2026-04-11

- Add MIT license
- Fix MSI install directory and empty package issue

## [v0.0.1](https://github.com/devmuaz/CoreDeck/releases/tag/v0.0.1) — 2026-04-11

- Initial release
- AVD listing, launching, stopping, and wipe & run
- Per-AVD emulator options (GPU, RAM, CPU, boot, audio, network, camera)
- Live log viewer with search and auto-scroll
- Emulator manager with threading and proper cleanup
- Platform support for Windows, macOS (Apple Silicon), and Linux
- macOS app bundle with code signing and notarization
- Windows MSI installer and ZIP portable packaging
- GitHub Actions CI/CD for build and release
