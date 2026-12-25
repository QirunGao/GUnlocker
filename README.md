# GUnlocker

GLauncher 使用的原神插件，不访问网络，只支持 x64。目前只支持国际服 `GenshinImpact.exe` 7.3 的特定构建，由文件信息和特征码共同确认。

## 编译

需要 Visual Studio 2022（C++ 桌面开发，v143 工具集）：

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" GUnlocker.sln /p:Configuration=Release /p:Platform=x64
```

输出在 `bin\x64\Release`。使用时需要 `GUnlocker.dll` 和 `config.ini`，放在同一文件夹中，在 GLauncher 的插件页导入。

## 代码结构

| 位置 | 内容 |
| --- | --- |
| `src\Game\Targets.h` | 目标清单：功能要读取、调用或 hook 的所有游戏位置 |
| `src\Game\Layout.h` | 对象字段和指令内位置的清单 |
| `src\Game\Modules` | 每个游戏 EXE 一个文件，填写上面两份清单的地址、特征和偏移 |
| `src\Game\GameModule.cpp` | 按 EXE 选择模块，并核对全部特征 |
| `src\Config` | 参数清单和配置文件的读取 |
| `src\Features` | 每个功能一个文件，接口都在 `Features.h` |
| `src\Core\Hook.cpp` | 唯一安装 hook 和修改游戏代码的地方 |
| `src\Core\Hooks.cpp` | 功能列表，每个功能提供 `Install` |

- 支持新的 EXE：在 `Modules` 添加一个文件，并加入 `GameModule.cpp` 的 `kModules`。漏填目标或偏移会编译失败。
- 添加功能：把新目标加入 `Targets.h` 和每个模块，写好 `Install`，在 `Features.h` 声明后加入 `Hooks.cpp` 的列表。
- 添加参数：加入 `Config.h` 的清单和 `config.ini`。

全部特征在游戏启动前核对一次，加载后在内存中再核对一次，任何一项不符都不会启动。`ImageTest <游戏程序> <config.ini>` 可以在不运行游戏的情况下检查特征和 hook 安装。

## 与启动器的接口

定义见 `src\Api\GUnlockerApi.h`；修改时必须同步修改 GLauncher 的 `Core\Launch\UnlockerContract.cs`。

- `GUnlocker_GetApiVersion`：接口版本，启动器要求完全一致。
- `GUnlocker_CheckGame`：在启动游戏前读取游戏文件，核对版本和所有特征码。
- 共享内存 `Local\GUnlocker.Handshake.<进程 ID>` 与事件 `Local\GUnlocker.Finished.<进程 ID>`：传入配置和日志路径，传回初始化结果。任何功能准备失败都会报告失败，由启动器结束游戏。

`config.ini` 说明所有选项的名称、分组、类型、默认值和范围（`Min`、`Max`），启动器据此生成界面、校验并写出全部参数。GUnlocker 只检查参数是否齐全、格式是否正确，不检查范围，因此请不要在游戏运行时手动写入超出范围的值。`Restart = 1` 表示重启游戏后生效，`Warning` 是关闭选项前显示的提示。

## 许可证

AGPL-3.0，见 [LICENSE](LICENSE)。代码来自 FufuLauncher.UnlockerIsland，保留其版权声明；包含 MinHook，其许可证见 `src\MinHook` 中的文件。
