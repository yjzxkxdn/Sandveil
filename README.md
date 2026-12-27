# SANDVEIL · 砂幕

**把谐波留下骨架，让气声重新生长。**

![Sandveil 1.2.0 界面](docs/images/sandveil-1.2.0.png)

`Windows x64` · `VST3 Fx` · `Stereo → Stereo` · `纯传统 DSP` · `AGPL-3.0-or-later`

[![Release](https://img.shields.io/github/v/release/yjzxkxdn/Sandveil?display_name=tag&sort=semver)](https://github.com/yjzxkxdn/Sandveil/releases)
[![License: AGPL v3+](https://img.shields.io/badge/License-AGPL--3.0--or--later-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078D4)

Sandveil（砂幕）是一个开源的立体声 VST3 效果器：用相位一致性从输入中保留**相干谐波骨架 H**，同时把残差 N 的幅度谱与快速响度轮廓交给独立白噪声，重新合成一层可雕琢的**再生气声 N₂**。它不是 EQ、混响或 AI 模型，而是一条完全确定、离线、可解释的频谱重构管线。

> 当前正式版本 **1.2.0**，7 个工厂 Atmosphere，52 个宿主参数，支持全 16 带 / Mid+Side 的深度包络、随机颗粒、周期颗粒与逐带设计，以及独立的谐波/气声倾斜 EQ。

---

## 它有什么不同

```text
输入 X ── 相位曲率置信度 + 软掩码 ─┬── H = m·X ── 谐波骨架（保留原相位）
                                   │
                                   └── N = (1−m)·X（残差蓝图）
                                               │
                                        独立白噪声 × N 的谱包络
                                               │
                                     16 带快响度匹配 + SHEEN / AIR EQ
                                               │
                                   Side HF MOSAIC / 随机 GRAIN / 周期 PULSE
                                               │
                                          N₂ 再生气声
                                               │
                    输出湿声 = CORE × H + AIR × N₂ ── MIX ── OUTPUT
```

| 层 | 它做什么 | 关键控制 |
|---|---|---|
| **H · 谐波骨架** | 保留相位在时间、频率邻域内一致的稳定分音 | `CORE`、`COHERENCE`、`HARM EQ` |
| **N₂ · 再生气声** | N 只当轮廓蓝图：新的白噪声继承残差的明暗与呼吸，不是把原残差直接放出来 | `AIR`、`SHEEN`、`WIDTH`、`AIR EQ` |
| **自然动态** | N₂ 跟随残差在 16 个带上的快速真实响度起伏 | `ENV DEPTH` 0–200%，全带 Mid+Side |
| **随机颗粒** | 每带独立泊松散粒快包络，在平滑素材上造出细碎星砂或粗砂 | `GRAIN`、`RATE`，全带 Mid+Side，与自然包络独立 |
| **周期颗粒** | 规则钟形脉冲，可单用或与随机层相乘；1–1000 Hz，可逐带设计 | `P.FREQ`、`P.DEPTH`、`PER-BAND` |
| **侧向碎光** | 只对 N₂ 的高频 Side 做块状开/暗，形成宽而有节奏的玻璃砖质感 | `MOSAIC`、`BLOCK`、`DENSITY`、`FROM` |

核心算法全部是可读的 C++17：Hann STFT、相位二阶曲率、smoothstep 软门、16 带 Linkwitz–Riley 分频、单极点包络、白噪声、泊松散粒与确定性散列。没有神经网络、外部模型、采样素材、遥测、联网或授权检查。

## 下载与安装

前往 **[GitHub Releases](https://github.com/yjzxkxdn/Sandveil/releases)** 下载最新的 Windows x64 发行包：

- `Sandveil-VST3-1.2.0-win64.zip`：官方未签名发行二进制，解压得到完整的 `Sandveil.vst3` 文件夹。
- Source code（zip / tar.gz）：由 GitHub 从本仓库标签自动打包的完整源代码。

安装只需把整个 `Sandveil.vst3` 复制到例如 `C:\Program Files\Common Files\VST3\`，重启 DAW 并重新扫描 VST3。请插入双声道立体声轨道或总线；单声道轨道不支持。首次加载可能遇到未签名提示，发行页附 SHA-256 校验值。

**从小白到进阶的完整说明、全部参数、预设表和实战配方，请看 [《Sandveil / 砂幕 1.2.0 详细使用说明》](docs/USER_GUIDE.zh-CN.md)。**

## 快速开始

默认工厂程序 **STARDUST** 已设置好一个平衡起点：

| 旋钮 | 默认 | 一句话 |
|---|---:|---|
| `MIX` | 100% | 全湿声；降低可并行保留更多原始干声 |
| `CORE` | 100% | 谐波骨架 H 的电平 |
| `AIR` | 140% | 整层再生气声 N₂ 的电平 |
| `COHERENCE` | 0.46 | 调低保留更多 H；调高让更多残差进入 N₂ |
| `SHEEN` | +4 dB | 仅 N₂ 高频渐进增亮 |
| `WIDTH` | 112% | 仅 N₂ 的立体声宽度 |
| `HARM EQ` / `AIR EQ` | 0 dB | 分别只塑形 H / N₂ 的宽倾斜 EQ |
| `ENV DEPTH` | 100% | N₂ 跟随真实快速响度的程度；0% 更平滑，>100% 更夸张 |
| `GRAIN` / `RATE` | 0% / 45 Hz | 凭空加入全频随机颗粒；默认关闭 |
| `P.FREQ` / `P.DEPTH` | 12 Hz / 0% | 规则周期快包络；默认关闭，可独立使用 |
| `MOSAIC` 系列 | 72% 等 | 仅 N₂ Side 高频的块状明暗，不是全频颗粒 |
| `OUTPUT` | −0.8 dB | 最终输出修剪，0.94 以上进入温和软膝 |

三条立刻能听出区别的路线：

1. **更自然的气声**：从 STARDUST 出发，`GRAIN=0`、`P.DEPTH=0`，调 `COHERENCE 0.38–0.48`、`AIR 115–150%`、`SHEEN +2…+6 dB`、`WIDTH 105–125%`、`ENV DEPTH 75–125%`。
2. **给平滑长音撒上星砂**：`CORE 85–100%`、`AIR 125–150%`、`MOSAIC 0%`、`ENV DEPTH 100%`、`GRAIN 25–50%`、`RATE 60–110 Hz`。GRAIN 是随机全频，不喜欢高频方砖时关掉 MOSAIC 它仍工作。
3. **让频谱内部缓慢呼吸**：`GRAIN 0%`、`P.FREQ 4–12 Hz`、`P.DEPTH 25–45%`；点击 **PER-BAND** 后让低频带慢而较深、高频带快而较浅。注意较深的周期/随机颗粒会抬高瞬态峰值，请降 `OUTPUT` 或 `AIR` 留余量。

更完整的并联/人声/铺底/总线调法、逐带表、故障排查见 [详细使用说明](docs/USER_GUIDE.zh-CN.md)。

## 仓库内容

本仓库只保留开源发布所需的生产内容：

```text
Sandveil/
├── CMakeLists.txt              # 只构建唯一的发行目标 SandveilVST (VST3)
├── Source/
│   ├── SandveilEngine.{h,cpp}  # DSP、相位软掩码、噪声再生、16 带包络、颗粒与内部仪表
│   ├── SandveilBands.h         # LR4 分频树
│   ├── SandveilParameters.{h,cpp} # APVTS 参数、7 个工厂 Atmosphere
│   ├── PluginProcessor.{h,cpp} # VST3 处理器、状态、PDC
│   └── PluginEditor.{h,cpp}    # 真实编辑器：频谱、动画、18+32 旋钮
├── docs/
│   ├── USER_GUIDE.zh-CN.md     # 详细使用说明
│   ├── BUILDING.md             # 构建指南
│   └── images/                 # 实际界面截图
├── licenses/JUCE-LICENSE.md    # JUCE 上游许可与依赖说明
├── THIRD_PARTY_NOTICES.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── .github/workflows/build.yml
├── LICENSE                     # AGPL-3.0-or-later 完整文本
└── README.md
```

不包含调试截图/离线测试渲染器等 QA 辅助程序、自动化测试脚本、旧版本或旧分支、研发报告、编译缓存、个人路径配置与历史发行包。克隆后是干净的源码，不含任何二进制或构建产物。

## 从源码构建

需要 **CMake ≥ 3.22**、**Git**、支持 C++17 的编译器与平台 SDK。Windows 推荐 Visual Studio 2022 / MSVC x64（含 Windows SDK）；Ninja 可选。第一次配置会自动获取固定版本的 **JUCE 8.0.10**，也可用本地 JUCE 源码离线构建：

```powershell
# 在当前源码目录（或任意 ASCII 路径的克隆）中：
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target SandveilVST_VST3 --parallel

# 或者使用本机已安装的 JUCE 源码，不联网拉取：
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSANDVEIL_JUCE_DIR="C:/path/to/JUCE"
cmake --build build --target SandveilVST_VST3 --parallel
```

构建产物位于 `build/SandveilVST_artefacts/Release/VST3/Sandveil.vst3`。Windows 非 ASCII 路径上若 JUCE 资源工具异常，请把代码克隆到纯 ASCII 路径或用目录联接；Visual Studio 生成器、产物位置及更多排错见 [BUILDING.md](docs/BUILDING.md)。Push / PR 到 `main` 时 GitHub Actions 会在 `windows-2022` 运行器上从零配置并构建 VST3，产物作为 workflow artifact 上传。

## 开源许可

本项目以 **[GNU Affero General Public License v3.0 or later](LICENSE)** 开源。你可以自由使用、研究、修改和再分发；分发修改版或通过网络向用户提供修改版时，请遵守 AGPL 的完整对应源码和相同许可要求。

构建依赖 [JUCE Framework 8.0.10](https://github.com/juce-framework/JUCE)。JUCE 模块采用 **AGPLv3 / 商业许可**双授权；本仓库及官方离线构建选择 AGPLv3 路线。若你想闭源分发或采用其他不符合 AGPLv3 的许可，需自行取得 JUCE 商业许可及项目版权持有人的授权。详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 与 [JUCE 许可说明](licenses/JUCE-LICENSE.md)。

Sandveil 原创代码与文档：Copyright © 2026 Sandveil Audio / yjzxkxdn 及贡献者。

---

### English overview

**Sandveil** is an open-source, offline Windows x64 VST3 stereo effect written in C++17 on JUCE. It preserves a phase-coherent harmonic core **H** through a phase-curvature soft mask, then uses the residual's magnitude and fast 16-band loudness envelopes as a blueprint for a newly regenerated white-noise air layer **N₂**. It offers independent harmonic/air tilt EQs, full-band natural, random (Poisson), and periodic grain envelopes, per-band periodic design, high-side mosaic gating, and adjustable stereo air width. The official binary is unsigned. Licensed under **AGPL-3.0-or-later**; JUCE is used under its AGPLv3 option. Read the [detailed Chinese user guide](docs/USER_GUIDE.zh-CN.md) or [build from source](docs/BUILDING.md).
