# Strata Hub

`StrataHub` is the launcher/project manager. It stores its project library in the user data directory as `hub_projects.json`.

- **Projects** lists known `.strataproj` files.
- **Open** launches `StrataEditor` next to the Hub executable.
- **Add** accepts a `.strataproj` file or a project folder.
- **Remove From Hub** removes only the library entry.
- **Delete Project** removes the project folder after confirmation.
- **Create** makes a project from the same templates as the editor.
- **Updates** checks the public GitHub release endpoint. If a matching platform asset exists, **Update Now** downloads it, extracts it, and launches a staged installer that replaces the portable folder and restarts the Hub. Windows uses its native shell/tar/xcopy tools, not PowerShell.
- **About** shows the Hub version and build origin.

The Hub is local-only; it does not upload project data.

## Updater

The editor's **Help → Check for Updates…** and the Hub's **Updates** tab use `Engine/Core/Updater.cpp`. They query the public GitHub release API, select the matching Linux `.tar.gz` or Windows `.zip` asset, and offer **Update Now**. Downloads use WinHTTP on Windows and OpenSSL sockets on Linux; extraction uses `tar` and installation uses a small native shell/batch installer. The updater itself never invokes PowerShell, curl, or wget. Network/package failures are reported and do not disable the editor.
