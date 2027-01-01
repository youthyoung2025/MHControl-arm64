# DEX/smali patch points

The original `classes.dex` is not included in this repository. After disassembling it with baksmali 3.0.10, apply the following two changes.

## 1. `com/mcu/iVMS/app/CustomApplication.smali`

In `<clinit>`, remove the `gnustl_shared` load:

```smali
const-string v0, "gnustl_shared"
invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V
```

Replace it with `nop` (or remove the two instructions; the following `new-instance v0` supplies `v0` again).

## 2. `com/hikvision/netsdk/HCNetSDK.smali`

In the private constructor `<init>`, remove the loads of `hpr`, `gnustl_shared`, and `opensslwrap` from the initial try block:

```smali
const-string v0, "hpr"
invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V

const-string v0, "gnustl_shared"
invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V

const-string v0, "opensslwrap"
invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V
```

Keep the `try_start_3` / `try_end_12` labels and the `UnsatisfiedLinkError` catch around a single `nop`, or remove that empty try block together with its catch. The remaining libraries (`HCCore`, `HCCoreDevCfg`, ..., `hcnetsdk`) stay as-is.

## Native library layout

The rebuilt APK's native payload is a single ABI directory:

```text
lib/arm64-v8a/
  libhcnetsdk.so
  libHCCore.so
  libHCCoreDevCfg.so
  libHCGeneralCfgMgr.so
  libHCPlayBack.so
  libHCPreview.so
  libHCDisplay.so
  libHCAlarm.so
  libHCVoiceTalk.so
  libHCIndustry.so
  libNPQos.so
  libPlayCtrl.so
  libPlayCtrl_L.so
  libSystemTransform.so
  libcrypto.so
  libcryptoPrivate.so
  libssl.so
  libsslPrivate.so
  libAudioEngine.so
  libjnidispatch.so
  libMobileUtility.so      # this repository
  libstreamconfig.so       # this repository
```

The original `lib/armeabi-v7a/` directory is removed when repackaging.
