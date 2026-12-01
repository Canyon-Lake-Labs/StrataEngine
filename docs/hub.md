# Strata Hub

`StrataHub` is the launcher/project manager. It stores its project library in the user data directory as `hub_projects.json`.

- **Projects** lists known `.strataproj` files.
- **Open** launches `StrataEditor` next to the Hub executable.
- **Add** accepts a `.strataproj` file or a project folder.
- **Remove From Hub** removes only the library entry.
- **Delete Project** removes the project folder after confirmation.
- **Create** makes a project from the same templates as the editor.
- **Updates** checks the public GitHub release endpoint and opens the releases page.
- **About** shows the Hub version and build origin.

The Hub is local-only; it does not upload project data.

## Updater

The editor's **Help → Check for Updates…** and the Hub's **Updates** tab use `Engine/Core/Updater.cpp`. They query the public GitHub release API and report the latest tag, notes and release URL. The update check is in-process: WinHTTP on Windows and OpenSSL sockets on Linux. It does not spawn PowerShell, curl or wget. Network failure is reported without disabling the editor. The updater opens the release page rather than silently replacing binaries.
