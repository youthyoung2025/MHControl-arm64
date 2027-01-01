# MHControl arm64-v8a compatibility build

针对 `MHControl 1.6.2`（包名 `com.mcu.iVMS.phoneh16`）的 `arm64-v8a` 兼容改造试验。

原始 APK 的 57 个原生库均为 `armeabi-v7a`，在只支持 `arm64-v8a` 的 Android 设备上会被安装器拦截。本仓库保存了改造所需的 64 位兼容代码、重打包脚本和一份已签名试验 APK。

## 仓库内容

| 文件 | 说明 |
|---|---|
| `dist/MHControl-arm64-v8a-v3.apk` | 已签名试验包，约 58 MB，仅包含 `arm64-v8a` 原生库 |
| `native/mobileutility/mobileutility.c` | 64 位 `libMobileUtility.so` 兼容实现 |
| `native/streamconfig/streamconfig.c` | 64 位 `libstreamconfig.so` 最小兼容层 |
| `tools/build_apk.py` | 将原始 APK、编译后的 DEX 和 arm64 库重新打包 |
| `tools/build_native.ps1` | 使用 Android NDK 编译以上两个兼容库 |
| `PATCHES.md` | DEX 中需要修改的 smali 位置 |

## 当前状态

- **v1**：只加入 20 个从上游 SDK 包提取的 `arm64-v8a` 库。
  - 通过 IP 添加设备时闪退：缺少 `libMobileUtility.so`。
- **v2**：加入自行编译的 `libMobileUtility.so`。
  - 通过 IP 添加设备不再在此处崩溃。
  - 进入预览时闪退：缺少 `libstreamconfig.so`。
- **v3**：加入自行编写的 `libstreamconfig.so` 兼容层，共 22 个 arm64 库。
  - 预览路径仍需真机验证。

已知限制：

- 原 `libPlayCtrl.so` 有 16 个旧 JNI 导出在 arm64 版中缺失，相关播放控制功能可能报错。
- 旧 APK 使用的部分可选库未包含 arm64 版本，例如 `sadp`、`RtspClientSDK`、`CASClientSDK`、`UdpClient`、`streamconfig` 之外的 CAS/UDP 模块、`vudroid` 等。
- `libstreamconfig.so` 是返回默认码流能力的最小兼容实现，并非原始海康实现；画质切换、码流参数下发等行为可能与原版不同。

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

`mobileutility.c` 中的 AES 密钥前缀和 IV 是从原始 32 位库恢复的协议常量，用于保持旧版协议兼容，不代表任何用户凭据。`dist/` 中的 APK 使用临时调试密钥签名，对应私钥未进入仓库。

## 上游来源

- 20 个 arm64 原生库及配套 JAR：<https://github.com/DeedeeMaa/thermal_tracker_android>
  - 路径：`app/src/main/jniLibs/arm64-v8a/`
- 目标应用 `MHControl 1.6.2` 由使用者自行提供；本仓库只保存改造后的试验 APK。
