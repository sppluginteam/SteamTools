SteamTools
==========

将 SteamWorks 的接口开放给 SourcePawn 使用。

SteamTools 是一个**纯 SourceMod 扩展**（不依赖 Metamod:Source），让 SourcePawn
插件可以直接调用 Steamworks API。扩展与具体游戏无关：它只与 Steamworks SDK
通信，因此同一份构建可以运行在所有 Source 游戏上。

功能
----

* 支持 SourceMod **1.12** 与 **1.13**。
* 支持 **32 位（x86）** 与 **64 位（x64）**；64 位扩展位于
  `addons/sourcemod/extensions/x64/`。
* 无需 Metamod:Source：由 SourceMod 自身加载，兼容 Metamod:Source 1.x 与 2.0。
* 服务器浏览信息、Steam 身份验证、用户统计、HTTP 请求以及 Steam 游戏协调器
  （Game Coordinator）消息收发。
* 示例插件：[`plugin/steamtools.sp`](plugin/steamtools.sp)，覆盖了扩展的全部 native 与
  forward。

安装
----

1. 下载与你的平台、SourceMod 版本以及服务器位数匹配的发布包。
2. 将压缩包中的文件复制到游戏服务器目录：

   ```text
   addons/sourcemod/extensions/steamtools.ext.dll      (32 位，Windows)
   addons/sourcemod/extensions/x64/steamtools.ext.dll (64 位，Windows)
   addons/sourcemod/scripting/include/steamtools.inc
   ```

   Linux 下扩展文件名为 `steamtools.ext.so`。
3. 确认 `addons/sourcemod/extensions/steamtools.autoload` 存在（发布包中已包含），
   这样扩展才会被自动加载。
4. 重启服务器，在控制台查看 `STEAMTOOLS` 日志。

使用
----

```sourcepawn
#pragma semicolon 1

#include <sourcemod>
#include <steamtools>

public void OnPluginStart()
{
    PrintToServer("VAC is %s", SteamTools_IsVACEnabled() ? "active" : "inactive");
}
```

所有 native 均以 `SteamTools_` 开头，所有 forward 也以 `SteamTools_` 开头，HTTP
辅助类为 `SteamToolsHTTPRequest` methodmap。完整 API 及每个 native 的说明请见
[`Pawn/includes/steamtools.inc`](Pawn/includes/steamtools.inc)。

测试插件需要知道当前游戏的 AppID 才能请求玩家的 Steam 统计信息，该值来自
`sm_steamtools_appid` 控制变量（默认为 `0`）：

```text
sm_steamtools_appid 440
```

兼容性
-------

扩展基于 Steamworks SDK 1.32 编译。`SteamTools_SetAdvertiseServerActive` 使用
的较新的 `SteamGameServer014` 接口是手动查找的，因此构建并不需要最新版的 SDK
头文件。如果因为游戏自带的 Steamworks 运行库过旧而导致扩展加载失败，请按下面
的步骤更新 Steamworks SDK Redist：

1. 停止游戏服务器。
2. 下载 SteamCMD 并执行：

   ```text
   steamcmd +login anonymous +app_update 1007 +quit
   ```

   App 1007 即 Steamworks SDK Redist，SteamCMD 会将其放在
   `steamapps/common/Steamworks SDK Redist/` 目录下。
3. 将其中对应平台与位数文件覆盖到游戏原有的 Steamworks 文件上，保持目录结构
   不变。Windows 下通常是 `steamclient.dll`/`steamclient64.dll`，Linux 下通常是
   `steamclient.so`，可能还包含 tier0_s、vstdlib_s、steamwebrtc 等依赖库。
4. 重启服务器并再次查看扩展日志。

编译
----

依赖：

* [AMBuild 2.2.4](https://github.com/alliedmodders/ambuild) 或更高版本
* 支持 C++17 的编译器（Visual Studio 2019+ 或 GCC 7+ / Clang 6+）
* [SourceMod](https://github.com/alliedmodders/sourcemod) 源码
  （SourceMod 1.12 对应 `1.12-dev`，SourceMod 1.13 对应 `master`）
* [Steamworks SDK](https://github.com/rlabrecque/SteamworksSDK) 源码
  （提交 `3aa76d12fa787eec528e404fb7d9268bb02eaf28`）

Windows：

```bat
build.bat
```

Linux：

```sh
./build.sh
```

两个脚本都会编译 32 位与 64 位版本，并将发布包输出到 `dist/`。

许可协议
--------

SteamTools 基于 GNU GPL v3 发布，并附带 AlliedModders 例外条款，详见
[LICENSE](LICENSE)。项目参考了 Kyle Sanderson 与 AlliedModders 团队的
[SM-SteamWorks](https://github.com/alliedmodders/SM-SteamWorks)。
