SteamTools
==========

Exposing SteamWorks functions to SourcePawn.

SteamTools is a **pure SourceMod extension** (no Metamod:Source dependency) that
gives SourcePawn plugins access to the Steamworks API.  It is game agnostic:
the extension only talks to the Steamworks SDK, so a single build works on
every Source game.

Features
--------

* SourceMod **1.12** and **1.13** support.
* **32-bit (x86)** and **64-bit (x64)** builds; the 64-bit binary is installed
  in `addons/sourcemod/extensions/x64/`.
* No Metamod:Source requirement - the extension is loaded by SourceMod itself
  and works with Metamod:Source 1.x as well as 2.0.
* Server browser integration, Steam authentication, user stats, HTTP requests
  and Steam Game Coordinator messaging.
* Example plugin: [`plugin/steamtools.sp`](plugin/steamtools.sp), which exercises
  every native and forward of the extension.

Installation
------------

1. Download the release package for your platform, SourceMod version and
   server architecture.
2. Copy the contents of the package into your game server directory:

   ```text
   addons/sourcemod/extensions/steamtools.ext.dll   (32-bit, Windows)
   addons/sourcemod/extensions/x64/steamtools.ext.dll (64-bit, Windows)
   addons/sourcemod/scripting/include/steamtools.inc
   ```

   On Linux the extension is called `steamtools.ext.so`.
3. Make sure `addons/sourcemod/extensions/steamtools.autoload` exists (it is
   included in the packages) so that the extension is loaded automatically.
4. Restart the server and check the console for `STEAMTOOLS` messages.

Usage
-----

```sourcepawn
#pragma semicolon 1

#include <sourcemod>
#include <steamtools>

public void OnPluginStart()
{
    PrintToServer("VAC is %s", SteamTools_IsVACEnabled() ? "active" : "inactive");
}
```

All natives are prefixed with `SteamTools_`, all forwards with `SteamTools_`
and the HTTP helper is the `SteamToolsHTTPRequest` methodmap.  See
[`Pawn/includes/steamtools.inc`](Pawn/includes/steamtools.inc) for the complete
API and the documentation of every native.

The test plugin needs to know the AppID of the game that is running on the
server to request the Steam stats of the players.  It is read from the
`sm_steamtools_appid` convar, which defaults to `0`:

```text
sm_steamtools_appid 440
```

Compatibility
-------------

The extension is compiled against Steamworks SDK 1.32.  The newer
`SteamGameServer014` interface used by `SteamTools_SetAdvertiseServerActive` is
looked up manually, so the build does not require the newest SDK headers. If
the extension fails to load because the game ships an older or incompatible
Steamworks redistributable, refresh the game's copy from Steamworks SDK Redist:

1. Stop the game server.
2. Download SteamCMD and run:

   ```text
   steamcmd +login anonymous +app_update 1007 +quit
   ```

   App 1007 is Steamworks SDK Redist. SteamCMD places it below its
   `steamapps/common/Steamworks SDK Redist/` directory.
3. Copy the matching platform and architecture files from that directory over
   the game's existing Steamworks files, preserving the directory layout. On
   Windows these are typically `steamclient.dll`/`steamclient64.dll`; on Linux
   they are typically `steamclient.so`. There may be other supporting files as
   well, such as a tier0_s, vstdlib_s, and/or steamwebrtc binary.
4. Restart the server and check the extension log again.

Building
--------

Requirements:

* [AMBuild 2.2.4](https://github.com/alliedmodders/ambuild) or newer
* A C++17 compiler (Visual Studio 2019+ or GCC 7+ / Clang 6+)
* A checkout of [SourceMod](https://github.com/alliedmodders/sourcemod)
  (`1.12-dev` for SourceMod 1.12, `master` for SourceMod 1.13)
* A checkout of the [Steamworks SDK](https://github.com/rlabrecque/SteamworksSDK)
  (commit `3aa76d12fa787eec528e404fb7d9268bb02eaf28`)

On Windows:

```bat
build.bat
```

On Linux:

```sh
./build.sh
```

Both scripts build the 32-bit and the 64-bit binary and place the packages in
`dist/`.

License
-------

SteamTools is released under the GNU General Public License version 3 with the
AlliedModders license exception, see [LICENSE](LICENSE).  It is based on
[SM-SteamWorks](https://github.com/alliedmodders/SM-SteamWorks) by Kyle
Sanderson and the AlliedModders team.
