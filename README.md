# RME Channel Router

macOS 的通道拆分驱动和配套路由 App。参考 Windows RME WDM 的立体声通道划分，从 Core Audio 读取硬件的输入、输出和通道名称，让各组通道可在系统中独立选择，也可为 Safari 等应用指定输出。由 GeekAudio 独立开发。

**源码公开，非商业用途免费。** 项目代码采用 [PolyForm Noncommercial License 1.0.0](LICENSE)，商业用途需另行取得授权。第三方商标、图标及其他素材的权利归各自权利人所有。

## 下载与安装

支持 macOS 14.2 及以上，适用于 Intel 和 Apple 芯片。完整安装包包含 0.2.2 版 App、HAL 驱动和桥接服务。

[下载 v0.2.2 完整安装包](https://github.com/GeekAudio/RME-Channel-Router/releases/download/v0.2.2/RME-Channel-Router-0.2.2.pkg) · [SHA-256 校验文件](https://github.com/GeekAudio/RME-Channel-Router/releases/download/v0.2.2/SHA256SUMS.txt)

App、HAL 驱动与桥接服务采用 ad-hoc 签名，安装包未经 Developer ID 签名或 Apple 公证。将安装包和校验文件放在同一目录，可运行 `shasum -a 256 -c SHA256SUMS.txt` 核对。

1. 连接声卡并确认「音频 MIDI 设置」能看到设备。需要驱动的机型先安装对应的 RME 官方驱动。选择 Class Compliant 模式时使用 macOS 提供的 USB 音频支持。
2. 打开完整安装包，按提示安装，然后重启 Mac。
3. 从「应用程序」打开 RME Channel Router，选中声卡并点击「启动路由」。所选声卡有输入通道时，按提示允许麦克风访问。

## 界面截图

| 为应用指定输出 | 分别查看播放与录制状态 |
| --- | --- |
| ![应用分流，Safari 走 Phones，音乐走 ADAT](docs/screenshots/applications.png) | ![通道设备的播放和录制各有状态列](docs/screenshots/channels.png) |
| **选择系统可见的通道** | **深色模式** |
| ![按方向独立勾选系统设备](docs/screenshots/selection.png) | ![深色模式下的通道设备](docs/screenshots/channels-dark.png) |

截图使用 Digiface USB 的通道布局和示例应用分配，设备序列号已隐藏。

## 选择系统通道与应用输出

- **系统播放与录制**。在「通道设备」查看通道名称，再到「系统设置 → 声音」或录制软件中选择所需设备。
- **应用分流**。打开目标应用，在 Router 的「应用分流」页为该应用选择输出通道。按 macOS 提示允许系统音频录制。选择「系统默认」可让该应用恢复跟随系统输出。Router 按进程归属识别 Safari 的 WebKit 音频进程。
- **后台运行与设置**。关闭窗口后 Router 继续在菜单栏运行。退出 App 会停止桥接和进程分流。右上角齿轮可打开设置，启用登录启动和窗口置顶。界面深浅跟随系统，字号固定。

从 0.2.2 起，在「通道设备 → 系统显示…」可分别勾选播放和录制通道。路由运行时点击「确定」，系统设备列表会实时更新。每张声卡独立保存勾选，默认显示全部。Digiface USB 的设备名称示例为 `RME 播放 · ADAT 01/02` 和 `RME 录制 · ADAT 01/02`。应用分流列表优先显示 Core Audio 正在输出音频的应用。

播放和录制各有独立的状态列。「可用」表示系统已识别该设备，「使用中」表示有应用正在使用该虚拟设备，「已隐藏」表示它已从系统设备列表中隐藏。仅一侧有通道时，另一侧显示「—」。应用分流可以直接走硬件输出，具体分流情况请看「应用分流」页。

## 声卡与通道布局

0.2.2 通过厂商、型号、设备名称和 UID 识别 RME 声卡。选择声卡后，Router 按 Core Audio 实际提供的输入和输出分别配对，组数随硬件模式、扩展端口和采样率变化。

| 系列 | 适配范围 |
| --- | --- |
| Fireface、Babyface | UC、UCX、UFX、400、800、802 和 Babyface 各代 |
| Digiface、MADIface | USB、AES、AVB、Dante、Ravenna、Pro、XT 等机型 |
| HDSP、HDSPe、Hammerfall | Multiface、RPM、RayDAT、AIO、AES、MADI、MADI FX、AoX 等 |
| ADI-2、ADI-2/4、OctaMic XTC | 按当前 USB 音频模式读取通道，保留实际输入名称 |
| USB.IO、USB.MADI | 使用驱动向 Core Audio 提供的通道布局 |

可用性取决于当前 macOS 和厂商驱动能否提供音频设备。通过 ADAT、MADI 或网络接入的扩展设备使用主声卡公开的通道。各系列的 Mac 驱动与连接模式可查阅 [RME 官方下载页](https://rme-audio.de/downloads.html)。

| 声卡 | 采样率 | 播放 | 录制 |
| --- | --- | ---: | ---: |
| Fireface UFX | 44.1 kHz | 15 组 | 15 组 |
| Digiface USB | 48 kHz | 17 组（含 Phones 33/34） | 16 组 |

- 支持 RME 及通过 USB、FireWire、PCI 或 Thunderbolt 连接的兼容 Core Audio 声卡。每个方向最多 512 路，支持单向设备和 8–768 kHz Float32 PCM 流。奇数布局的最后一路按单声道处理，录制时复制到左右声道，播放时取左右平均值。
- 应用分流规则按声卡保存。采样率或通道数改变时，Router 重新枚举并按通道名匹配原有规则。找不到对应输出时暂停该规则。旧版仅有驱动 UID 的规则可在设置中手动导入。
- 通道名称以硬件报告为准。TotalMix 的 Main、Phones 1 和 Phones 2 是已分配的硬件输出。在 Fireface UFX 上，常见分配为 AN 1/2、PH 9/10 和 PH 11/12。

## TotalMix 与 Loopback

本驱动不修改 TotalMix 的硬件混音矩阵或 Loopback 开关。为独立扬声器播放，在 TotalMix 选择 Options → Reset Mix → Straight playback；Total Reset 的默认配置还会把各播放通道汇总到 Main。

录制设备始终读取对应的 RME 输入流，不会额外模拟一份输出混音，也不会自动开启所有 Loopback。需要录制输出时，在 TotalMix 相应 Hardware Output 上打开 Loopback。App 的“按硬件输出 / Loopback 命名”采用声卡实际报告的对应输出名，不改变实际信号。

在 RME 驱动将某组输入替换为 Loopback 后，软件无法同时从这组官方输入流取回被替换的物理信号。需要并行保留两种信号时，需在 TotalMix 中使用其他可用通道。

## 构建与验证

需要 Xcode / macOS SDK。默认构建 x86_64 和 arm64 两种架构。无需第三方代码依赖。

```sh
bash script/build.sh
bash script/test.sh
bash script/package.sh
```

构建产物位于 `~/Library/Caches/RMEChannelRouter/Build`，安装包与 App ZIP 位于 `dist`。使用缓存目录构建是为了避免 Documents 的文件提供程序给 `.app` 写入 Finder 元数据而破坏签名。Codex Run 按钮执行 `script/build_and_run.sh`。

测试覆盖 UFX、Digiface、单向及奇数通道枚举、通道名重定位、设备身份隔离、30 路信号的映射、多录制客户端读取、格式拒绝、采样率属性、时钟、环形历史缓冲、失效数据、非数值数据、XPC 内存映射和无效命令。

Digiface USB（48 kHz）已实测系统设备勾选、排序和恢复。此前 Safari 分流至 Phones 33/34 时，TotalMix 左右声道均有电平，耳机可听到测试音。其他系列的识别与通道布局通过模拟数据验证。高采样率、大通道数持续收发、Loopback 录制和热插拔仍需对应硬件实测。

## 结构

- `Driver/`：Core Audio AudioServerPlugIn，负责系统通道设备和音频 IO。
- `Engine/`：RME 硬件音频桥、进程 Tap、共享内存服务。
- `Shared/`：按样本时间索引的无锁音频历史缓冲及 XPC 连接。
- `App/`：SwiftUI 界面、固定字号、规则保存和后台运行。
- `Resources/Branding/`：图标 PNG、官方 RME 字标源文件、原 TotalMix 图标参考及早期 ImageGen 草稿提示词。最终图标沿用原版底板与字标，功能图形由确定性的矢量绘制脚本合成。
- `script/`：构建、测试、打包、卸载。

## 卸载和回退

退出 Router 后，从仓库运行 `bash script/uninstall.command`，或双击构建产物中的 `dist/卸载 RME Channel Router.command`。输入管理员密码后，脚本停止桥接服务并把 App、驱动及服务文件移至 `/Users/Shared/RMEChannelRouter-Uninstalled-时间/`。完成后手动重启 Mac。原 RME 驱动、TotalMix 配置和 Router 的应用分流规则均保留。

完整安装包覆盖旧版本之前，会将已有组件备份到 `/Library/Application Support/RME Channel Router/Backups/`。

## 官方参考

- [RME Fireface UFX 手册](https://www.rme-audio.de/download/fface_ufx_e.pdf)：Windows WDM 通道划分、TotalMix 与 Loopback。
- [Apple Core Audio 进程音频 Tap](https://developer.apple.com/documentation/coreaudio/capturing-system-audio-with-core-audio-taps)：按进程捕获与静音行为。
