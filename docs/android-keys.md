# 安卓系统键

简体中文 · [English](android-keys.en.md)

系统键通过 USB 或 BLE 的 HID Consumer Control（消费控制键）报告发送。键名和 Python API 区分系统桌面、最近应用和全部应用。普通 `KEY HOME` 发送键盘页的 Home 键，应用通常用它定位到行首。

## 串口与 CLI

按 [配置与配对](setup-and-testing.md) 连入目标，并在持续串口会话中输入：

```text
ANDROID_STATUS
```

通道返回 `OK ANDROID_READY` 后，再逐个发送按键。

```text
ANDROID HOME
ANDROID BACK
ANDROID ALL_APPS
```

`ANDROID_STATUS` 返回 `OK ANDROID_READY` 或 `OK ANDROID_WAITING`。USB 就绪表示共享的 USB HID 端点可接收报告。BLE 就绪表示唯一的加密连接已订阅系统键报告。系统键收到 `OK HID_SENT`，表示报告已发送。应在目标界面确认系统实际执行了动作。

| 键名 | 意图 | Consumer Usage |
| --- | --- | --- |
| `HOME` | 回到系统桌面 | `0x0223` |
| `BACK` | 系统返回 | `0x0224` |
| `RECENTS` | 打开最近应用视图 | `0x029F` |
| `ALL_APPS` | 打开全部应用列表 | `0x01A2` |
| `VOLUME_UP` | 增大音量 | `0x00E9` |
| `VOLUME_DOWN` | 降低音量 | `0x00EA` |
| `VOLUME_MUTE` | 切换静音状态 | `0x00E2` |

## Python API

```python
from esp32_hid_bridge import AndroidKey, HidBridge

with HidBridge("/dev/cu.usbserial-example") as bridge:
    bridge.set_mode("USB")
    if bridge.android_ready():
        bridge.android_key(AndroidKey.HOME)
        bridge.android_key("back")
```

`android_key()` 接受枚举或不区分大小写的键名。接口将一次按下和释放作为一条串口指令。串口输入的键名使用大写。批量调用请保留同一个 `with` 会话。

## 目标兼容性

系统处理取决于 Android 版本、厂商键位映射和启动器。旧版 Android 可能不映射 `RECENTS`。固件为 `ALL_APPS` 发送 `0x01A2`。AOSP 为该 Usage 提供兜底映射，应用列表能否打开取决于启动器。测试音量键时，观测用例实际使用的音频流。 [Android 键码](https://developer.android.com/reference/android/view/KeyEvent) · [AOSP 通用键位映射](https://android.googlesource.com/platform/frameworks/base.git/%2B/refs/heads/main/data/keyboards/Generic.kl)

从旧版固件升级后，在目标的蓝牙设置里忘记此桥接设备，再重新配对，让目标读取新版 HID 报告描述符。
