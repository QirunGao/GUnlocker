# GUnlocker

[GLauncher](https://github.com/QirunGao/GLauncher) 使用的原神插件，不访问网络。提供解锁帧率、视角与镜头、自由视角、界面和快捷操作等功能，全部可以在启动器中开关。

**只支持国际服 `GenshinImpact.exe` 7.3，64 位。** 游戏更新后需要等待新版本；不支持的游戏版本不会启动。

> [!WARNING]
> 插件会修改运行中的游戏，可能违反游戏的服务条款并导致账号被封禁，风险自负。

## 使用

1. 在 [Releases](https://github.com/QirunGao/GUnlocker/releases) 下载 `GUnlocker-<版本>.zip` 并完整解压。
2. 在 GLauncher 的插件页点击“导入”，选择 `GUnlocker.dll`。它旁边必须有 `config.ini`。
3. 打开“启用 GUnlocker”，然后启动游戏。

更新时重新导入新版本即可，已有的参数会保留。游戏运行时不能更新。

插件没有签名，可能会被安全软件拦截。

## 其他

编译和开发见 [DEVELOPMENT.md](DEVELOPMENT.md)。

许可证为 AGPL-3.0，见 [LICENSE](LICENSE)。代码来自 FufuLauncher.UnlockerIsland，保留其版权声明；包含 MinHook，其许可证见 `src\MinHook` 中的文件。
