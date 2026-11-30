# -*- coding: utf-8 -*-
"""
YOLO 验证（测试）页后台脚本: 按窗口句柄抓图 -> 推理 -> 输出标注结果图

用法:
    # 单张: 抓一次指定窗口并推理
    python infer_ui.py --weights best.pt --hwnd 0x01234567 --out output/ui/result.jpg
    # 图片验证: 直接推理本地图片
    python infer_ui.py --weights best.pt --image 1.jpg --out output/ui/result.jpg
    # 连续: 循环抓图推理（界面点「停止」结束）
    python infer_ui.py --weights best.pt --hwnd 0x01234567 --mode continuous --interval 0.05 --out output/ui/result.jpg

输出约定（界面按前缀解析，统一为 ASCII）:
    [INFO] ...
    [RESULT] boxes=N ms=X
"""
import argparse
import ctypes
import os
import sys
import time
from ctypes import wintypes

import cv2
import numpy as np

PW_RENDERFULLCONTENT = 0x00000002
SRCCOPY = 0x00CC0020


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [
        ("biSize", wintypes.DWORD),
        ("biWidth", ctypes.c_long),
        ("biHeight", ctypes.c_long),
        ("biPlanes", wintypes.WORD),
        ("biBitCount", wintypes.WORD),
        ("biCompression", wintypes.DWORD),
        ("biSizeImage", wintypes.DWORD),
        ("biXPelsPerMeter", ctypes.c_long),
        ("biYPelsPerMeter", ctypes.c_long),
        ("biClrUsed", wintypes.DWORD),
        ("biClrImportant", wintypes.DWORD),
    ]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [
        ("bmiHeader", BITMAPINFOHEADER),
        ("bmiColors", wintypes.DWORD * 3),
    ]


_user32 = ctypes.windll.user32
_gdi32 = ctypes.windll.gdi32

_user32.IsWindow.argtypes = [wintypes.HWND]
_user32.IsWindow.restype = wintypes.BOOL
_user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
_user32.GetWindowRect.restype = wintypes.BOOL
_user32.GetDC.argtypes = [wintypes.HWND]
_user32.GetDC.restype = wintypes.HDC
_user32.GetWindowDC.argtypes = [wintypes.HWND]
_user32.GetWindowDC.restype = wintypes.HDC
_user32.ReleaseDC.argtypes = [wintypes.HWND, wintypes.HDC]
_user32.ReleaseDC.restype = ctypes.c_int
_user32.PrintWindow.argtypes = [wintypes.HWND, wintypes.HDC, wintypes.UINT]
_user32.PrintWindow.restype = wintypes.BOOL

_gdi32.CreateCompatibleDC.argtypes = [wintypes.HDC]
_gdi32.CreateCompatibleDC.restype = wintypes.HDC
_gdi32.CreateDIBSection.argtypes = [wintypes.HDC, ctypes.POINTER(BITMAPINFO),
                                    wintypes.UINT, ctypes.POINTER(ctypes.c_void_p),
                                    wintypes.HANDLE, wintypes.DWORD]
_gdi32.CreateDIBSection.restype = wintypes.HBITMAP
_gdi32.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
_gdi32.SelectObject.restype = wintypes.HGDIOBJ
_gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
_gdi32.DeleteObject.restype = wintypes.BOOL
_gdi32.DeleteDC.argtypes = [wintypes.HDC]
_gdi32.DeleteDC.restype = wintypes.BOOL
_gdi32.BitBlt.argtypes = [wintypes.HDC, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                          ctypes.c_int, wintypes.HDC, ctypes.c_int, ctypes.c_int,
                          wintypes.DWORD]
_gdi32.BitBlt.restype = wintypes.BOOL


def capture_window(hwnd):
    """用 PrintWindow 抓窗口（含被遮挡的部分），失败回退 BitBlt"""
    hwnd = wintypes.HWND(hwnd)
    if not _user32.IsWindow(hwnd):
        raise RuntimeError("window handle invalid")

    rect = wintypes.RECT()
    if not _user32.GetWindowRect(hwnd, ctypes.byref(rect)):
        raise RuntimeError("GetWindowRect failed")
    w = rect.right - rect.left
    h = rect.bottom - rect.top
    if w <= 0 or h <= 0:
        raise RuntimeError("window size invalid (minimized?)")

    hdc_screen = _user32.GetDC(None)
    hdc_mem = _gdi32.CreateCompatibleDC(hdc_screen)
    if not hdc_mem:
        _user32.ReleaseDC(None, hdc_screen)
        raise RuntimeError("CreateCompatibleDC failed")

    bmi = BITMAPINFO()
    bmi.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
    bmi.bmiHeader.biWidth = w
    bmi.bmiHeader.biHeight = -h      # 负值 = 自上而下存像素
    bmi.bmiHeader.biPlanes = 1
    bmi.bmiHeader.biBitCount = 32
    bmi.bmiHeader.biCompression = 0  # BI_RGB

    bits = ctypes.c_void_p()
    hbmp = _gdi32.CreateDIBSection(hdc_mem, ctypes.byref(bmi), 0,
                                   ctypes.byref(bits), None, 0)
    if not hbmp:
        _gdi32.DeleteDC(hdc_mem)
        _user32.ReleaseDC(None, hdc_screen)
        raise RuntimeError("CreateDIBSection failed")

    old_obj = _gdi32.SelectObject(hdc_mem, hbmp)
    ok = _user32.PrintWindow(hwnd, hdc_mem, PW_RENDERFULLCONTENT)
    if not ok:
        hdc_win = _user32.GetWindowDC(hwnd)
        if hdc_win:
            _gdi32.BitBlt(hdc_mem, 0, 0, w, h, hdc_win, 0, 0, SRCCOPY)
            _user32.ReleaseDC(hwnd, hdc_win)

    buf = (ctypes.c_ubyte * (w * h * 4))()
    ctypes.memmove(buf, bits, w * h * 4)
    img = np.frombuffer(buf, dtype=np.uint8).reshape(h, w, 4)[:, :, :3].copy()

    _gdi32.SelectObject(hdc_mem, old_obj)
    _gdi32.DeleteObject(hbmp)
    _gdi32.DeleteDC(hdc_mem)
    _user32.ReleaseDC(None, hdc_screen)
    return img


def parse_hwnd(text):
    s = str(text).strip()
    if not s:
        return 0
    try:
        if s.lower().startswith("0x"):
            return int(s, 16)
        if any(c in "abcdefABCDEF" for c in s):
            return int(s, 16)
        return int(s, 10)
    except ValueError:
        return 0


def load_image(path):
    """读取本地图片（cv2.imread 不支持中文路径，改用 imdecode）"""
    data = cv2.imdecode(np.fromfile(path, dtype=np.uint8), cv2.IMREAD_COLOR)
    if data is None:
        raise RuntimeError("image read failed: %s" % path)
    return data


def save_result(img, out_path):
    """先写临时文件再原子替换，避免界面读到半张图"""
    tmp = out_path + ".tmp.jpg"
    cv2.imwrite(tmp, img, [cv2.IMWRITE_JPEG_QUALITY, 90])
    os.replace(tmp, out_path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--weights", required=True, help="模型权重 .pt")
    ap.add_argument("--hwnd", help="窗口句柄（0x 前缀或十进制）；使用 --image 时可不填")
    ap.add_argument("--image", help="待验证图片路径；指定后不再抓窗口")
    ap.add_argument("--imgsz", type=int, default=640)
    ap.add_argument("--conf", type=float, default=0.25)
    ap.add_argument("--iou", type=float, default=0.45)
    ap.add_argument("--mode", default="single", choices=["single", "continuous"])
    ap.add_argument("--interval", type=float, default=0.05, help="连续模式每帧间隔(秒)")
    ap.add_argument("--out", default="output/ui/result.jpg")
    args = ap.parse_args()

    out_path = os.path.abspath(args.out)
    out_dir = os.path.dirname(out_path)
    os.makedirs(out_dir, exist_ok=True)

    image_mode = bool(args.image)
    if image_mode:
        if not os.path.isfile(args.image):
            print("[ERROR] image not found: %s" % args.image, flush=True)
            return 1
        hwnd = 0
    else:
        hwnd = parse_hwnd(args.hwnd)
        if not hwnd or not _user32.IsWindow(wintypes.HWND(hwnd)):
            print("[ERROR] invalid hwnd: %s" % args.hwnd, flush=True)
            return 1

    print("[INFO] loading model %s" % os.path.basename(args.weights), flush=True)
    from ultralytics import YOLO
    model = YOLO(args.weights)
    model.to("cpu")
    print("[INFO] ready", flush=True)

    def grab(ref=None):
        if ref is not None and not _user32.IsWindow(wintypes.HWND(ref)):
            raise RuntimeError("window closed")
        return capture_window(hwnd)

    def detect(frame):
        t0 = time.perf_counter()
        results = model.predict(frame, imgsz=args.imgsz, conf=args.conf,
                                iou=args.iou, device="cpu", verbose=False)
        ms = int((time.perf_counter() - t0) * 1000)
        r = results[0]
        n = 0 if r.boxes is None else len(r.boxes)
        annotated = r.plot()        # BGR 标注图
        return annotated, n, ms

    if image_mode:
        try:
            frame = load_image(args.image)
            annotated, n, ms = detect(frame)
            save_result(annotated, out_path)
            print("[RESULT] boxes=%d ms=%d" % (n, ms), flush=True)
            return 0
        except Exception as e:
            print("[ERROR] %s" % e, flush=True)
            return 1

    if args.mode == "single":
        frame = grab()
        annotated, n, ms = detect(frame)
        save_result(annotated, out_path)
        print("[RESULT] boxes=%d ms=%d" % (n, ms), flush=True)
        return 0

    try:
        while True:
            frame = grab(hwnd)
            annotated, n, ms = detect(frame)
            save_result(annotated, out_path)
            print("[RESULT] boxes=%d ms=%d" % (n, ms), flush=True)
            if args.interval > 0:
                time.sleep(args.interval)
    except KeyboardInterrupt:
        print("[INFO] stopped", flush=True)
    except Exception as e:
        print("[ERROR] %s" % e, flush=True)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
