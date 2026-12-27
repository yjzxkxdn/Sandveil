# 更新日志

本项目的正式发行版本说明。版本号遵循 `MAJOR.MINOR.PATCH`；所有版本均面向 Windows x64 VST3 立体声效果器。

## 1.2.0 — 2026-12-27 · 开源发布

这是 Sandveil 的首个公开源代码与 GitHub Release 版本，同时将 1.2.0 的完整功能以开放源代码形式发布（AGPL-3.0-or-later）。

### 新功能

- **无顶棚英雄区频谱**：输入 X（冰蓝）与谐波 H（金色）的实时轮廓取消高度封顶，强音时会越过英雄区覆盖标题区；新增更快、更远的全频沙幕碎片与底部噪声喷泉动画，全部由真实引擎内部仪表驱动。
- **独立 HARM EQ / AIR EQ**：各为 −12…+12 dB 的一键宽倾斜 EQ，以 1 kHz 为轴；HARM EQ 只塑形谐波核心 H，AIR EQ 只塑形再生气声 N₂，0 dB 精确旁路。原 TONE 更名为 SHEEN，参数 ID/默认保持兼容。
- **周期快包络 P.FREQ / P.DEPTH**：每带一个规则钟形周期脉冲，1–1000 Hz、深度 0–100%，RMS 补偿；可在 GRAIN=0 时独立使用，也可与随机 GRAIN 相乘叠加。全 16 带、Mid 与 Side 同带共用包络。
- **PER-BAND 逐带设计师**：GRAIN 模块内新增 16 带 ×（频率/深度）共 32 个真实宿主参数。默认全带统一宏；打开详情时从宏复制到各带再无跳变解除链接；BACK 保留编辑，UNIFY ALL 以 Band 01 为模板统一并返回宏模式。工厂预设切换回统一模式。
- 新增对应试听与更完整的开源源码文档。仓库只含生产源码、手册、必要许可与界面截图，不包含研发测试/调试辅助工具或缓存。

### 兼容性

- 原有 7 个工厂 Atmosphere（STARDUST、PRISM AIR、VELVET GLASS、HYPERREAL、MONO AURA、AIR ETCH、LIQUID CHROME）的音色参数保持不变；新增参数在工厂程序中为中性：ENV DEPTH 100%、GRAIN 0%、RATE 45 Hz、HARM EQ/ AIR EQ 0 dB、P.FREQ 12 Hz、P.DEPTH 0%。
- 默认 STARDUST 的渲染听感向后兼容 1.0.0 的原始默认声音（新增层的默认均为精确旁路或不改变旧输出）。
- 宿主参数总数 52（含两个布尔控制与逐带参数）。

## 1.1.0

### 新功能

- **ENV DEPTH（Fast Env Depth，0–200%）**：在 16 带时间域上把残差 N 的真实快响度包络更灵活地雕刻到 N₂：`gain^D`。100% 为原始自然跟踪，0% 只保留谱塑形，>100% 夸大快起伏。全 16 带、Mid+Side。
- **GRAIN / RATE**：全 16 带、Mid+Side 的独立泊松随机散粒快包络。GRAIN 0–100% 控制深度，RATE 12–160 Hz 控制平均到达率与颗粒粗细（指数衰减时间常数约 0.6/RATE 秒），含 RMS 统计补偿。
- 界面扩宽重绘至 1740×800，新增 GRAIN SCULPT 模块、动态噪声砂粒与全频飞行颗粒视觉；加入 GRAIN 模块与配套文档。
- 保持输出余量与自动化平滑；`GRAIN=0%、ENV=100%` 默认路径保持旧声音。

## 1.0.0

### 初始版本

- Windows x64 VST3 立体声效果器，纯传统离线 DSP。
- 相位曲率置信度软掩码提取相干谐波 H；残差转 M/S，用白噪声 × 逐频点残差谱包络再生 N₂；16 带快速响度匹配、立体声宽度与 MID 注入高频 synthetic side。
- SHEEN（原 TONE）、WIDTH、AIR、CORE、COHERENCE、SIDE MOSAIC（MOSAIC、BLOCK、DENSITY、FROM）、MIX、OUTPUT 与 BYPASS。
- 7 个工厂 Atmosphere 与真实编辑器可视化；宿主状态保存与延迟补偿。

---

[查看完整使用说明](docs/USER_GUIDE.zh-CN.md) · [下载正式发行](https://github.com/yjzxkxdn/Sandveil/releases)
