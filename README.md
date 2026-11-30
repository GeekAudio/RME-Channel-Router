# RME Channel Router

macOS 的 RME 通道拆分驱动和配套路由 App。参考 Windows RME WDM 的立体声通道划分，从 Core Audio 读取当前硬件的输入、输出及通道名称。当前 App 为 0.2.1 本机开发版，非 RME 官方发行。

## 提供的功能

- 输入和输出独立枚举。Fireface UFX 在 44.1 kHz 下为 15 组播放、15 组录制。Digiface USB 在 48 kHz 下为 17 组播放、16 组录制，其中 33/34 为 Phones 输出。
- 支持 RME 及通过 USB、FireWire、PCI 或 Thunderbolt 连接的 Core Audio 声卡。每个方向最多 512 路，支持单向设备和 8–384 kHz Float32 PCM 流。奇数布局的最后一个单声道在立体声虚拟录制端复制到左右声道，播放时取左右平均值。
- 采样率或通道数改变时重新枚举，应用分配按通道名重新定位。找不到对应输出时暂停该分配。
- 为应用保存指定输出通道。按进程归属识别 Safari 等应用由 launchd 启动的 WebKit 音频进程。
- 录制读取 RME 官方驱动返回的信号。TotalMix 开启某组硬件输出的 Loopback 后，对应录制设备读取该输出混音，替代该组物理输入。
- 菜单栏运行、可选登录启动、窗口置顶；应用分配按硬件身份保存。旧版仅有驱动 UID 的规则可在设置中手动导入。
- 主窗口默认宽 700 点，最窄 620 点。顶部胶囊 Tab 切换页面，应用列表并排显示应用、输出和状态，通道表格并排对照播放和录制。
- 界面深浅跟随系统，字号固定；右上角齿轮可独立打开设置窗口，主界面不显示 Logo。

## 安装与使用

1. 保留并正常安装 RME 官方驱动，连接声卡。
2. 下载并打开 [v0.2.1 完整安装包](https://github.com/GeekAudio/RME-Channel-Router/releases/download/v0.2.1/RME-Channel-Router-0.2.1.pkg)，按提示安装 App、HAL 驱动和桥接服务，然后重启 Mac。
3. 从“应用程序”打开 RME Channel Router，启动路由，并允许麦克风访问。为应用分配输出时，按 macOS 提示允许系统音频录制。
4. 系统设置 → 声音、录制软件或会议应用中，选择所需的 `RME AN 1/2 · 播放/录制` 等通道。
5. App 内选择应用对应的输出。关闭窗口后仍在菜单栏运行；退出 App 会停止桥接和进程分流。

所有通道名称以原始通道为准：Main 通常分配至 AN 1/2，Phones 1/2 通常分配至 PH 9/10、PH 11/12。这些 TotalMix Control Room 名称不会额外增加设备数。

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

App、HAL 插件、共享内存服务使用本机 ad-hoc 签名；安装包未使用 Developer ID 签名或公证。

测试覆盖 UFX、Digiface、单向及奇数通道枚举、通道名重定位、设备身份隔离、30 路信号的映射、多录制客户端读取、格式拒绝、采样率属性、时钟、环形历史缓冲、失效数据、非数值数据、XPC 内存映射和无效命令。

这些是离线 / 本机进程测试，不能代替安装后在 Core Audio 宿主中的加载、实际扬声器输出、Loopback 录制、进程分流、热插拔、变采样率与长期稳定性验证。首版需要完成这些硬件测试后再作为稳定版本使用。

## 结构

- `Driver/`：Core Audio AudioServerPlugIn，负责系统通道设备和音频 IO。
- `Engine/`：RME 硬件音频桥、进程 Tap、共享内存服务。
- `Shared/`：按样本时间索引的无锁音频历史缓冲及 XPC 连接。
- `App/`：SwiftUI 界面、固定字号、规则保存和后台运行。
- `Resources/Branding/`：图标 PNG、官方 RME 字标源文件、原 TotalMix 图标参考及早期 ImageGen 草稿提示词。最终图标沿用原版底板与字标，功能图形由确定性的矢量绘制脚本合成。
- `script/`：构建、测试、打包、卸载。

## 卸载和回退

运行 `dist/卸载 RME Channel Router.command`，输入管理员密码。工具卸载本项目服务，并把本项目的 App 和驱动移至 `/Users/Shared/RMEChannelRouter-Uninstalled-时间/`，保留原 RME 驱动和 TotalMix 配置，然后重启 macOS。App 规则保存在本用户的偏好设置中，卸载工具不会删除。

更新前的本项目产物备份在 `/Library/Application Support/RME Channel Router/Backups/`。本次 TotalMix 重置前的工作区保存在本地 `Backups/TotalMix-before-reset-20261103-150257/`；该目录不纳入源码或安装包。

## 官方参考

- [RME Fireface UFX 手册](https://www.rme-audio.de/download/fface_ufx_e.pdf)：Windows WDM 通道划分、TotalMix 与 Loopback。
- [Apple Core Audio 进程音频 Tap](https://developer.apple.com/documentation/coreaudio/capturing-system-audio-with-core-audio-taps)：按进程捕获与静音行为。
