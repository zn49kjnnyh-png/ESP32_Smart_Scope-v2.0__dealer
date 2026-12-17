# 烧录前自动定位 ESP32-C3 原生 USB 串口（VID 0x303A / PID 0x1001）。
#
# 背景：platformio.ini 里没有固定 upload_port；Windows 上若同时存在 COM1/蓝牙串口等，
# PlatformIO 默认可能误选它们，出现 "Auto-detected: COM1 ... No serial data received"。
# 本脚本只在 upload 类目标、且用户没有显式配置 upload_port 时才介入：
#   - 找到 303A:1001 的 USB JTAG/serial 口 -> 选中它
#   - 找不到（例如板子没插、或用了 CH340/CP2102 串口芯片）-> 不干预，沿用 PlatformIO 默认逻辑
#
# 如需手动指定端口，在 platformio.ini 的 [env:esp32-c3-devkitm-1] 下加 upload_port = COMx 即可，
# 显式配置优先于本脚本。

import sys

Import("env")  # noqa: F821  (PlatformIO SCons 注入)


def _explicit_port():
    try:
        return (env.GetProjectOption("upload_port", "") or "").strip()
    except Exception:
        return ""


def _is_upload_target():
    try:
        from SCons.Script import COMMAND_LINE_TARGETS  # type: ignore

        return any(str(t).lower() in ("upload", "uploadfs", "uploadfsota") for t in COMMAND_LINE_TARGETS)
    except Exception:
        # 取不到目标列表时不冒险改端口
        return False


def _find_native_usb_c3():
    try:
        from serial.tools import list_ports
    except Exception as exc:  # pyserial 缺失：不干预
        print("[select_upload_port] pyserial unavailable: %s" % exc)
        return None

    candidates = []
    for p in list_ports.comports():
        if getattr(p, "vid", None) == 0x303A and getattr(p, "pid", None) == 0x1001:
            candidates.append(p.device)

    if not candidates:
        return None
    if len(candidates) > 1:
        print("[select_upload_port] 发现多个 ESP32 USB 串口 %s，使用第一个；如需固定请设置 upload_port" % candidates)
    return candidates[0]


if _is_upload_target() and not _explicit_port():
    port = _find_native_usb_c3()
    if port:
        env.Replace(UPLOAD_PORT=port)
        print("[select_upload_port] 已选中 ESP32-C3 USB 串口: %s" % port)
    else:
        print("[select_upload_port] 未找到 303A:1001 串口，沿用 PlatformIO 自动检测（板子是否已插好？）")
