<p align="center">
  <img alt="QVLauncher" src="/program_info/org.qvlauncher.QVLauncher.svg" width="96">
</p>

<p align="center">
  <b>QVLauncher</b> is a minimal, monochrome Minecraft launcher for managing multiple installations at once.<br />
  It is a redesigned and rebranded build of <a href="https://prismlauncher.org">Prism Launcher</a>.<br />
  <br />QVLauncher is <b>not</b> affiliated with or endorsed by the Prism Launcher, PolyMC or MultiMC projects.
</p>

<p align="center">
  <img alt="QVLauncher home screen" src="docs/screenshots/home.png" width="820">
</p>

## Screens

**Home** is the instance you are about to play: its newest screenshot fills the window as a blurred cover, with
the name in poster type, a short description (the instance's notes, or what it is and how long you have played
it), *Play* and *Configure*. The mod list, help and wiki sit along the bottom.

**Library** holds every instance as a card: icon and name, version and loader tags, play time, and an arrow
that opens it on Home. Double-click launches, right-click opens the full instance menu, groups and search work
as before.

<p align="center">
  <img alt="Library" src="docs/screenshots/library.png" width="410">
  <img alt="Profile" src="docs/screenshots/profile.png" width="410">
</p>

**Profile** shows the active account, switching between accounts, play statistics from all instances and the
skin as other players see it. Without an account it becomes a sign-in screen for Microsoft accounts.

**Configure** changes the things you touch most for one instance: memory, starting maximized, joining a server
on launch and JVM arguments. Anything you change becomes an instance override; *All settings* opens the full
instance editor.

**Settings** is a single card: sections on the left, rows on the right with switches at the far edge and quiet
input fields. Every option from Prism Launcher is still there.

<p align="center">
  <img alt="Settings" src="docs/screenshots/settings-minecraft.png" width="410">
  <img alt="Configure" src="docs/screenshots/configure.png" width="410">
</p>

## What is different from Prism Launcher

Only the interface and branding. Accounts, instances, mod loaders, Java management, mods, resource and shader
packs, worlds, screenshots, downloads, import/export and all settings are Prism Launcher's own code.

- **Look:** a dark graphite design with white as the only accent, translucent "glass" surfaces and pill-shaped
  actions. Type is Archivo, with *Archivo Expanded* for display type (bundled, SIL OFL); icons are an outline
  set based on Lucide (ISC). It is implemented as the *QVLauncher Dark* / *Light* themes
  ([`QVTheme`](launcher/ui/themes/QVTheme.cpp) and the tokenized
  [`qvlauncher.qss`](launcher/resources/qvtheme/qvlauncher.qss)); other themes stay selectable.
- **One window:** a slim rail (profile, home, library, settings, folders) and a top bar with the instance count,
  launch progress and your account. Settings, the profile and the instance editor are pages in the window;
  dialogs open as sheets over a blurred, dimmed window. Native file pickers and the Microsoft sign-in browser
  step stay native.
- **Window:** a custom title bar on a native Windows frame, so resizing, snapping, shadows and the minimize
  animation stay native. Other platforms keep their own decorations.
- **Launching:** the top bar shows the launch as it happens, with the launcher's own status messages and real
  progress, then "running"; failures and confirmations appear as short toasts.
- **Motion:** a short startup intro (Settings → General → "Play the startup animation"), smooth scrolling,
  animated switches, page transitions and an optional ambient light (Settings → General → "Ambient background
  animation"). Animations follow Windows' "Animation effects" setting.
- **Removed:** the background cat, and Prism's community links, news feed and updater, because they would point
  to Prism Launcher.

## Your Prism Launcher data

QVLauncher keeps its data in its own folder (`%APPDATA%\QVLauncher` when installed, next to `qvlauncher.exe`
for the portable ZIP) and never writes to Prism Launcher's. On first start it offers to **copy** your Prism Launcher data (settings, accounts, instances,
icons, themes); the originals are left untouched. Configuration and instance formats are unchanged, so
instances keep working in both launchers.

## Building on Windows

Requirements: Visual Studio 2022 or newer with the C++ workload (provides CMake, Ninja and vcpkg),
Qt 6.11.2 for MSVC with the `qtimageformats` and `qtnetworkauth` modules, a JDK 17, and the
`libraries/libnbtplusplus` submodule.

```sh
git submodule update --init libraries/libnbtplusplus
# Qt, e.g. with aqtinstall:
uvx --from aqtinstall aqt install-qt windows desktop 6.11.2 win64_msvc2022_64 -m qtimageformats qtnetworkauth --outputdir %USERPROFILE%\qvbuild\Qt
scripts\build-windows.bat
```

`scripts\build-windows.bat` configures a Release build, compiles, and installs a self-contained portable build
(Qt, plugins and the MSVC runtime included) into `dist\QVLauncher\`. Paths can be overridden with
`QV_VS`, `Qt6_DIR`, `QV_BUILD`, `QV_INSTALL` and `JAVA_HOME`.

### Installer

```sh
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
```

builds a Release, installs it into an empty staging folder and produces `release\<version>\QVLauncher-Setup.exe`
with `SHA256SUMS.txt` (NSIS 3 is expected in `%USERPROFILE%\qvbuild\nsis-dl\nsis-3.11` or `QV_NSIS`; `-NoBuild`
reuses the last build). The installer's interface is QVLauncher Setup ([`installer/qvsetup.cpp`](installer/qvsetup.cpp)), a
small Qt program in the launcher's design; [`win_install.nsi`](program_info/win_install.nsi.in) only unpacks it with
the application and runs it. It installs per user without administrator rights (default
`%LOCALAPPDATA%\Programs\QVLauncher`), updates an existing installation in place, registers in Apps & features and
removes exactly the files it installed. Instances, accounts and settings in `%APPDATA%\QVLauncher` are kept on update
and uninstall unless you choose to delete them.

The logo is generated by `program_info/genlogo.py`.

## API keys

The build still uses Prism Launcher's Microsoft and CurseForge API keys from [CMakeLists.txt](CMakeLists.txt),
which keeps Microsoft login and CurseForge working. Prism Launcher asks forks to use their own keys: before
distributing QVLauncher publicly, register your own and pass them with `-DLauncher_MSA_CLIENT_ID=...` and
`-DLauncher_CURSEFORGE_API_KEY=...`. Building with the provided keys means accepting the
[Microsoft Identity Platform Terms of Use](https://docs.microsoft.com/en-us/legal/microsoft-identity-platform/terms-of-use)
and the [CurseForge 3rd Party API Terms and Conditions](https://support.curseforge.com/en/support/solutions/articles/9000207405-curse-forge-3rd-party-api-terms-and-conditions).

## License and credits

All launcher code is available under the GPL-3.0-only license ([LICENSE](LICENSE)); third-party notices are in
[COPYING.md](COPYING.md). The logo and related assets in `program_info` are under the CC BY-SA 4.0 license.

QVLauncher is built on the work of the [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher),
PolyMC and MultiMC contributors.
