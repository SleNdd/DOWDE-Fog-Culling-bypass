# DOWDEMaphack

WinUI 3 C++/WinRT desktop patcher for `Warhammer 40,000: Dawn of War - Definitive Edition` (`W40k.exe`, x64).

## Build requirements

- Visual Studio 2022/2026 with the Desktop development with C++ workload.
- Windows App SDK runtime matching the `Microsoft.WindowsAppSDK` NuGet package used by the project.
- x64 configuration only.

## Runtime behavior

- The app requests administrator rights through `app.manifest`.
- Settings are stored in `%APPDATA%\DOWDEPRIKOL\config.json`.
- `Rescan` performs the AOB scan asynchronously and caches the address.
- The bypass toggle and global hotkey use the cached address only; they do not rescan or sleep.
- Closing the window hides it to the tray. Use the tray menu to restore, toggle, or exit.
