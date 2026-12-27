# 从源码构建 Sandveil

本文说明如何从干净源码构建唯一的发行目标：**SandveilVST （Windows x64 VST3 效果器）**。仓库不附带测试/调试目标、预编译二进制或构建缓存。

## 1. 环境要求

| 项目 | 建议/最低要求 |
|---|---|
| CMake | ≥ 3.22 |
| Git | 用于 CMake `FetchContent` 首次拉取 JUCE；使用本地 JUCE 时也需要它克隆仓库 |
| 编译器 | Visual Studio 2022 或 Build Tools 2022，MSVC x64，支持 C++17；需安装“使用 C++ 的桌面开发”和 Windows SDK |
| 构建器 | Ninja（推荐）或 Visual Studio 17 2022 生成器；构建命令行需要 CMake、Ninja 在 `PATH` 中，或使用完整路径 |
| 平台 | Windows x64 是官方构建/发行目标；其他平台未作为官方验证目标 |
| JUCE | 8.0.10。默认由 CMake 从上游获取；也可指定本地 JUCE 源码目录 |
| 网络 | 仅首次默认获取 JUCE 时需要；离线构建可预装 JUCE 并指定 `SANDVEIL_JUCE_DIR` |

> JUCE 在首次配置时由 `FetchContent` 拉取到构建目录，不会被下载进源码目录或提交到仓库。`CMakeLists.txt` 将标签固定为 `8.0.10`，而不是跟随上游不稳定的 HEAD，以保证可重复构建。

## 2. 推荐：Ninja 单配置构建

在 “x64 Native Tools Command Prompt for VS 2022” 中，或在已经加载 MSVC 环境的 PowerShell 中，进入源码目录后运行：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target SandveilVST_VST3 --parallel
```

只想生成插件目标；不需要构建其他示例或工具。构建完成后：

```text
build/SandveilVST_artefacts/Release/VST3/Sandveil.vst3
```

这个目录就是可复制安装的 VST3 bundle。可以打包它为 ZIP：

```powershell
Compress-Archive -Path build/SandveilVST_artefacts/Release/VST3/Sandveil.vst3 -DestinationPath Sandveil-VST3-win64.zip -Force
```

若你的 CMake/Ninja 不在当前终端 `PATH`，可使用完整路径；也可以先打开 “Developer PowerShell for VS 2022”，它通常会配置好工具链。

## 3. 使用本地 JUCE（离线构建）

如果已下载/克隆 JUCE 8，例如 `C:/dev/JUCE`（或已解包到任意 ASCII 路径），传入：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSANDVEIL_JUCE_DIR="C:/dev/JUCE"
cmake --build build --target SandveilVST_VST3 --parallel
```

- `SANDVEIL_JUCE_DIR` 是缓存变量，指向**包含 JUCE 根 `CMakeLists.txt`** 的源码根，而不是 `modules/` 子目录，也不是预编译安装目录。
- 指定后完全跳过网络拉取，使用你的 JUCE 8 源码。官方 1.2.0 发行版使用 JUCE 8.0.10 构建；更新的上游版本未承诺 ABI/API 完全兼容，请自行验证。
- 也可以把路径放在命令后面的 `--config Release`（仅多配置生成器需要）。Ninja 下单配置 `-DCMAKE_BUILD_TYPE=Release` 足够。

## 4. 使用 Visual Studio 2022 生成器

不想使用 Ninja 时，从普通 PowerShell 执行：

```powershell
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64
cmake --build build-vs --config Release --target SandveilVST_VST3 --parallel
```

多配置生成器不需要 `-DCMAKE_BUILD_TYPE`；`--config Release` 选择配置。产物通常位于：

```text
build-vs/SandveilVST_artefacts/Release/VST3/Sandveil.vst3
```

## 5. 修改代码后的增量构建

普通源码变更可重新运行 `cmake --build build --target SandveilVST_VST3 --parallel`，Ninja 会增量编译。如果修改了 `CMakeLists.txt`、切换 JUCE 路径/版本、拉取不同源码分支或怀疑头文件依赖不干净，请删除构建目录后全新配置，或：

```powershell
cmake --build build --target clean
# 或直接安全地删除你自己创建的纯构建目录，例如：
# Remove-Item -LiteralPath build -Recurse -Force
```

这只清理构建目录，不要删除源码目录。建议保持“build 在仓库根之外或已在 `.gitignore` 中”的习惯，避免误提交 `CMakeCache.txt`、对象文件、PDB 或 `Sandveil.vst3`。

## 6. Windows 非 ASCII 路径注意

JUCE 的 `juceaide`/资源编译辅助工具在部分 Windows 环境对含中文等非 ASCII 字符的源码路径可能处理不佳。若配置或资源步骤报路径/编码错误：

1. 优先把仓库克隆/解压到纯 ASCII 路径，如 `C:\dev\Sandveil` 或 `E:\Sandveil`；或
2. 保留源码原位，创建一个 ASCII 目录联接（junction）并从联接路径配置，例如（路径按需替换）：

   ```powershell
   cmd /c mklink /J E:\SandveilSrc "D:\你的路径\Sandveil"
   cmake -S E:\SandveilSrc -B E:\SandveilBuild -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build E:\SandveilBuild --target SandveilVST_VST3 --parallel
   ```

3. 不要修改源码文件编码来“修路径”；本项目源文件为 UTF-8，MSVC 构建已启用 `/utf-8`。

## 7. GitHub Actions 云端构建

仓库的 [`.github/workflows/build.yml`](../.github/workflows/build.yml) 在 push / pull request 到 `main` 以及手动 `workflow_dispatch` 时，在固定镜像 `windows-2022`（自带 Visual Studio 2022 x64 C++ 工具链）上：

1. 检出当前提交；
2. 使用 MSVC/Ninja 配置 Release 并自动拉取 JUCE 8.0.10；
3. 只构建 `SandveilVST_VST3`；
4. 把未签名的 `Sandveil.vst3` 打包成 `Sandveil-VST3-win64.zip` 并作为 workflow artifact 上传。

CI 产物用于验证源码可独立构建与开发测试，不代表已签名或已通过完整发行验证；正式版本以 Releases 页面为准。Action 的 checkout/upload-artifact 版本可按仓库维护需要升级。首次 fork/公开推送后，可在 Actions 页面手动 Run workflow 验证。

## 8. 可选：本地安装并加载自编译产物

把完整构建出的 `Sandveil.vst3` 目录复制到系统 VST3 目录，然后在 DAW 中重扫即可；不要在 DAW 运行时覆盖正在加载的 DLL。自编译二进制与官方 Release 的差异由你的编译器、JUCE 版本、优化选项导致，需自行验证兼容性。

## 9. 许可与依赖

构建会自动拉取 JUCE 或使用本地 JUCE。JUCE 8 模块为 AGPLv3 / 商业双授权；本仓库按 AGPL-3.0-or-later 分发并采用其 AGPLv3 路线。来源、固定版本、版权声明与上游依赖清单见根目录 [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)、[licenses/JUCE-LICENSE.md](../licenses/JUCE-LICENSE.md) 与上游 JUCE 仓库的 `LICENSE.md`。如使用商业 JUCE 版本，请自行确保持有有效许可；这不会自动改变项目源码的 AGPL 许可。

## 10. 构建故障速查

| 现象 | 可能原因与处理 |
|---|---|
| `cmake` / `ninja` 无法识别 | 未安装或不在 PATH；使用 Visual Studio Developer PowerShell、完整路径，或改用 VS 生成器 |
| 找不到 `cl.exe` / Windows SDK | 未在 MSVC x64 开发者环境运行；安装 VS 2022 C++ 桌面开发工作负载，或改用 VS 生成器（自动定位工具链） |
| 首次配置在下载 JUCE 时失败 | 网络无法访问 GitHub；重试，或克隆 JUCE 8 后用 `-DSANDVEIL_JUCE_DIR` 指向本地源码 |
| 指定本地 JUCE 报 `does not point to a JUCE source tree` | 路径应包含 JUCE 根 `CMakeLists.txt`；检查大小写/斜杠/缓存旧值，删构建目录重新配置 |
| 非 ASCII 路径资源/rc 错误 | 按第 6 节使用 ASCII 路径或目录联接 |
| 修改头文件后异常崩溃/布局不符 | 删除构建目录全量重建；避免复用另一套源码/ABI 的对象或 JUCE 缓存 |
| 目标名称不确定 | 本仓库 CMake 只定义 `SandveilVST` 插件，其 VST3 目标为 `SandveilVST_VST3`；查看 `cmake --build build --target help` |

完成构建后，使用说明、参数表和调音建议见 [USER_GUIDE.zh-CN.md](USER_GUIDE.zh-CN.md)。
