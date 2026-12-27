# Third-Party Notices / 第三方许可说明

Sandveil / 砂幕的原创源码、文档与界面截图（Copyright © 2026 Sandveil Audio / yjzxkxdn 及贡献者）以 **AGPL-3.0-or-later** 发布；完整文本见根目录 [LICENSE](LICENSE)。下列第三方组件保持其各自许可，不因本项目而改变。

## JUCE Framework 8.0.10

- **项目**：JUCE（ Jules' Utility Class Collection ）Framework
- **上游**：<https://github.com/juce-framework/JUCE>，固定 tag `8.0.10`
- **版权**：Copyright © Raw Material Software Limited（及其贡献者；以源码文件中的版权声明为准）
- **许可模式**：JUCE 8 模块采用 **GNU Affero General Public License v3（AGPLv3）** 与 **商业 JUCE 许可** 双授权。上游许可声明副本见 [licenses/JUCE-LICENSE.md](licenses/JUCE-LICENSE.md)。
- **本项目使用方式**：本仓库源码（包括官方 Windows x64 VST3 发行二进制）按其 **AGPLv3** 开源选项使用 JUCE。构建时由 CMake `FetchContent` 从上游获取 tag `8.0.10`（或由 `SANDVEIL_JUCE_DIR` 指向本地副本），JUCE 的源码不在本仓库中重复分发。官方发行的完整对应源码即本仓库对应 tag `v1.2.0`，加上可从上游获取的同版本 JUCE 及其构建脚本。
- **商业用途提示**：AGPL 允许商业使用，但要求遵守 AGPL 的源码开放与相同许可条款。若需闭源或其他不兼容 AGPLv3 的条款分发，须向 JUCE 权利方取得商业许可，并向本项目版权持有人取得另行授权。

JUCE 自身源码包含若干第三方组件，其各自的版权通知与许可文本位于 JUCE 上游源码树及其 `LICENSE.md` 中，**均不因本项目改变**。根据 JUCE 8.0.10 随附的通知，可能涉及的组件/许可类别包括（以实际构建所链接模块和上游文件为准）：

| 组件 | 上游声明许可类别 |
|---|---|
| JUCE Framework modules | AGPLv3 或 JUCE 8 商业许可 |
| AudioUnitSDK、Oboe | Apache 2.0 |
| FLAC、Ogg Vorbis、jpeglib、CHOC 等 JUCE 内置依赖 | BSD / ISC / 其他宽松许可，详见 JUCE 上游 |
| VST3 SDK（JUCE 内置） | Steinberg 专有许可 / GPLv3 选项，详见 JUCE 内 VST3 SDK 文本 |
| AAX SDK、LV2 SDK 等（未在本目标启用时同样不另行分发） | 各自上游许可 |
| HarfBuzz、SheenBidi、pnglib/zlib 等 | MIT / Apache / zlib 等，详见 JUCE 上游 |

完整目录和链接以 [licenses/JUCE-LICENSE.md](licenses/JUCE-LICENSE.md) 与上游 JUCE 树为准。

## 不包含的素材

- 本仓库**不包含**第三方音频采样、Loop、音乐或字体文件。界面截图来自本项目编辑器真实绘制，使用 Windows 系统现有字体（Segoe UI、Bahnschrift、Microsoft YaHei UI 等）渲染，仓库不重分发这些字体文件；二进制运行时使用目标系统安装的字体。
- 不包含 Suno、任何生成式音乐模型的权重、代码或服务；没有联网或外部模型推理。
- 7 个工厂 Atmosphere 只是本项目内置参数预设，不依赖外部素材。

## 免责声明

软件按 AGPLv3 的条款“按现状”提供，不对适销性、特定用途适用性或不侵权作担保；完整免责与责任限制见 [LICENSE](LICENSE)。本项目名称与文档中的说明不构成对第三方商标、JUCE 商业许可或法律意见的替代。
