# MHControl arm64-v8a compatibility build

> 面向 **海康威视 HCNetSDK / iVMS-4500 体系 Android 客户端** 的 64 位兼容改造与原生库整理。

本项目针对 `MHControl 1.6.2`（包名 `com.mcu.iVMS.phoneh16`，使用海康威视 `com.hikvision.netsdk`、`com.mobile.streamconfig` 等 SDK 组件）的 `arm64-v8a` 改造。原始 APK 包含 57 个 `armeabi-v7a` 的 `.so`，在只有 `arm64-v8a` 运行时的 Android 设备上会因 ABI 不匹配而安装失败。本仓库把海康威视设备网络 SDK 的 64 位原生库、两个兼容 shim 和重打包脚本整理在一起，并发布可安装的试验 APK。

**搜索关键词 / Search keywords：** 海康威视、Hikvision、HCNetSDK、iVMS-4500、iVMS4500、MHControl、Android arm64-v8a、64 位移植、`libhcnetsdk.so`、`libHCCore.so`、`libHCPlayBack.so`、`libPlayCtrl.so`、`libMobileUtility.so`、`libstreamconfig.so`、JNI、AES-256-CBC、安卓逆向。

## 下载

- **Release v3：** <https://github.com/youthyoung2025/MHControl-arm64/releases/tag/v3>
- **Release 附件：** `MHControl-arm64-v8a-v3.apk`
- **仓库内副本：** [`dist/MHControl-arm64-v8a-v3.apk`](dist/MHControl-arm64-v8a-v3.apk)
- **APK SHA-256：** `5ecd59c1ff21c5bac53b5907a9deb7438b8ed7ff03549fc05836aa6355ecd52a`

APK 仅包含 `arm64-v8a` 原生库，使用临时调试证书签名。

## 海康威视相关原生库

### 来自 HCNetSDK Android SDK 包的 20 个 arm64-v8a 库

以下文件来自上游仓库 `DeedeeMaa/thermal_tracker_android` 的 `app/src/main/jniLibs/arm64-v8a/`，属于海康威视 HCNetSDK / iVMS Android SDK 的原生组件：

| 库 | 作用 |
|---|---|
| `libhcnetsdk.so` | 海康威视 HCNetSDK 的 JNI 入口 |
| `libHCCore.so` | 设备连接、协议、会话等 SDK 核心 |
| `libHCCoreDevCfg.so` | 设备配置 |
| `libHCGeneralCfgMgr.so` | 通用配置管理 |
| `libHCPreview.so` | 实时预览 |
| `libHCPlayBack.so` | 录像回放 |
| `libHCVoiceTalk.so` | 语音对讲 |
| `libHCAlarm.so` | 报警与布防 |
| `libHCDisplay.so` | 显示相关 |
| `libHCIndustry.so` | 行业功能 |
| `libPlayCtrl.so` / `libPlayCtrl_L.so` | 海康媒体播放/解码控制 |
| `libNPQos.so` | 网络传输/QoS |
| `libSystemTransform.so` | 媒体/系统数据转换 |
| `libcrypto.so` / `libssl.so` / `libcryptoPrivate.so` / `libsslPrivate.so` | SDK 随附的 OpenSSL 与私有加密/SSL 组件 |
| `libAudioEngine.so` | 音频引擎 JNI |
| `libjnidispatch.so` | JNA 原生分发库 |

### 本仓库编译/编写的 64 位兼容库

| 库 | 源码 | 说明 |
|---|---|---|
| `libMobileUtility.so` | [`native/mobileutility/mobileutility.c`](native/mobileutility/mobileutility.c) | 实现 `com.hik.mobileutility.MobileUtility` 的 64 位 JNI。完整实现 `AES_CBC_Encrypt` / `AES_CBC_Decrypt`：AES-256-CBC、原 32 位库中恢复的固定密钥前缀、IV `00..0F`、零字节补齐、标准 Base64。RSA、二维码、热成像等接口为占位实现。用于修复添加设备时的 `libMobileUtility.so not found` 闪退。 |
| `libstreamconfig.so` | [`native/streamconfig/streamconfig.c`](native/streamconfig/streamconfig.c) | 实现 `com.mobile.streamconfig.StreamConfigJNI` 的最小 64 位兼容层，返回默认的主/子码流能力、分辨率和码率配置。用于修复预览阶段的 `libstreamconfig.so not found` 闪退；它不是海康原始实现，画质切换等行为可能不同。 |

### DEX 修改

原 `classes.dex` 需要按 [`PATCHES.md`](PATCHES.md) 去掉 `gnustl_shared`、`hpr`、`opensslwrap` 的 `loadLibrary` 调用，然后把 22 个 `.so` 放入 `lib/arm64-v8a/`。

## 当前状态

- **v1**：只加入 20 个上游 SDK 库 → 通过 IP 添加设备时缺少 `libMobileUtility.so`。
- **v2**：补入 `libMobileUtility.so` → 添加设备流程通过，进入预览时缺少 `libstreamconfig.so`。
- **v3**：补入 `libstreamconfig.so` 兼容层，共 22 个 arm64 库。预览路径还需要真机继续验证。

已知限制：原 `libPlayCtrl.so` 有 16 个旧 JNI 导出在 arm64 版本中缺失；`sadp`、`RtspClientSDK`、`CASClientSDK`、`UdpClient`、`vudroid` 等旧可选模块没有 arm64 版本，相关功能可能报错或闪退。

## 构建

仓库不包含原始 APK 和完整反编译代码。

1. 准备原始 `MHControl 1.6.2` APK，提取 `classes.dex`，使用 baksmali 3.0.10 反汇编：

   ```powershell
   baksmali d classes.dex -o smali
   ```

2. 按 [`PATCHES.md`](PATCHES.md) 修改两个 smali 文件，再用 smali 3.0.10 回编：

   ```powershell
   smali assemble -a 27 -o classes.dex smali
   ```

3. 获取上游仓库中的 20 个 arm64 库，并编译两个兼容库：

   ```powershell
   .\tools\build_native.ps1
   ```

4. 将 22 个 `.so` 放入同一个目录，然后重打包、对齐、签名：

   ```powershell
   python tools/build_apk.py original.apk classes.dex arm64_libs unsigned.apk
   zipalign -p -f 4 unsigned.apk aligned.apk
   apksigner sign --ks debug.keystore --out MHControl-arm64-v8a.apk aligned.apk
   ```

## 脱敏说明

本仓库未包含：

- 真机 IP、端口、配对码、设备序列号、账号或手机号
- adb/logcat 日志、截图、应用数据
- 原始 `base.apk`、完整反编译 smali 源码
- 签名 keystore / 私钥

`mobileutility.c` 中的 AES 密钥前缀和 IV 是从原始 32 位库恢复的协议常量，用于保持旧版协议兼容，不代表用户凭据。`dist/` 中的 APK 使用临时调试密钥签名，对应私钥未进入仓库。

## 上游来源

- 20 个 arm64 原生库及配套 JAR：<https://github.com/DeedeeMaa/thermal_tracker_android>
  - 路径：`app/src/main/jniLibs/arm64-v8a/`
- 目标应用 `MHControl 1.6.2` 由使用者自行提供；本仓库只保存改造后的试验 APK。
