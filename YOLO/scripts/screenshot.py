# -*- coding: utf-8 -*-
"""
自动截图工具
用法:
    python screenshot.py --region 0,0,1920,1080 --interval 2 --count 100 --out ../datasets/my_dataset/images/train
    python screenshot.py --select           # 鼠标框选区域后开始截图
参数:
    --region    x,y,w,h  截图区域（屏幕坐标），不填则框选
    --interval  秒       截图间隔，默认 1.0
    --count     张       截图总数，0 表示一直截到 Ctrl+C，默认 0
    --out       目录     保存目录，默认 ../datasets/my_dataset/images/train
    --prefix    前缀     文件名前缀，默认 img
    --monitor   编号     多显示器时指定显示器，默认 0（主屏）
"""
import argparse
import os
import sys
import time
from datetime import datetime

import mss
import cv2
import numpy as np


def select_region(monitor_idx=0):
    """让用户在屏幕上框选一个区域，返回 (x, y, w, h)"""
    import tkinter as tk
    from PIL import ImageGrab

    # 先抓全屏让用户选
    with mss.mss() as sct:
        mon = sct.monitors[monitor_idx + 1]  # monitors[0] 是全部
        shot = sct.grab(mon)
        img = np.array(shot)  # BGRA
        img_bgr = cv2.cvtColor(img, cv2.COLOR_BGRA2BGR)

    # 用 OpenCV 的选择 ROI（支持鼠标拖框）
    r = cv2.selectROI("Select region (drag to select, Enter to confirm, c to cancel)",
                      img_bgr, showCrosshair=True, fromCenter=False)
    cv2.destroyAllWindows()
    x, y, w, h = map(int, r)
    if w == 0 or h == 0:
        return None
    # 转成屏幕绝对坐标（加上 monitor 偏移）
    return x + mon["left"], y + mon["top"], w, h


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--region", default=None, help="x,y,w,h")
    ap.add_argument("--interval", type=float, default=1.0)
    ap.add_argument("--count", type=int, default=0, help="0 = until Ctrl+C")
    ap.add_argument("--out", default="../datasets/my_dataset/images/train")
    ap.add_argument("--prefix", default="img")
    ap.add_argument("--monitor", type=int, default=0)
    args = ap.parse_args()

    out_dir = os.path.abspath(args.out)
    os.makedirs(out_dir, exist_ok=True)

    if args.region:
        x, y, w, h = map(int, args.region.split(","))
    else:
        print("[INFO] 请在弹出的窗口中用鼠标框选截图区域，按 Enter 确认...")
        sel = select_region(args.monitor)
        if sel is None:
            print("[ERROR] 未选择区域，退出")
            sys.exit(1)
        x, y, w, h = sel
        print(f"[INFO] 选中区域: x={x}, y={y}, w={w}, h={h}")

    region = {"left": x, "top": y, "width": w, "height": h}
    print(f"[INFO] 开始截图，间隔 {args.interval}s，"
          f"{'共 ' + str(args.count) + ' 张' if args.count else '按 Ctrl+C 停止'}")
    print(f"[INFO] 保存目录: {out_dir}")

    n = 0
    try:
        with mss.mss() as sct:
            while True:
                shot = sct.grab(region)
                img = np.array(shot)
                img_bgr = cv2.cvtColor(img, cv2.COLOR_BGRA2BGR)
                ts = datetime.now().strftime("%Y%m%d_%H%M%S_%f")[:-3]
                fname = f"{args.prefix}_{ts}.jpg"
                cv2.imwrite(os.path.join(out_dir, fname), img_bgr,
                            [cv2.IMWRITE_JPEG_QUALITY, 95])
                n += 1
                print(f"  [{n}] saved {fname}")
                if args.count and n >= args.count:
                    break
                time.sleep(args.interval)
    except KeyboardInterrupt:
        print("\n[INFO] 用户中断")
    print(f"[DONE] 共保存 {n} 张图片到 {out_dir}")


if __name__ == "__main__":
    main()
