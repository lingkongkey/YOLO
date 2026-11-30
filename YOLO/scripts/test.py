# -*- coding: utf-8 -*-
"""
YOLO 测试 / 推理脚本
用法:
    # 对单张图片推理
    python test.py --weights ../output/runs/detect/train/weights/best.pt --source test.jpg
    # 对目录批量推理
    python test.py --weights best.pt --source ../datasets/my_dataset/images/val
    # 调用摄像头实时检测
    python test.py --weights best.pt --source 0
    # 视频
    python test.py --weights best.pt --source video.mp4
"""
import argparse
import os
import sys

from ultralytics import YOLO


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--weights", required=True, help="模型权重 .pt")
    ap.add_argument("--source", required=True,
                    help="图片/目录/视频/摄像头(0)")
    ap.add_argument("--conf", type=float, default=0.35)
    ap.add_argument("--imgsz", type=int, default=640)
    ap.add_argument("--device", default="cpu")
    ap.add_argument("--save", action="store_true", default=True,
                    help="保存结果")
    ap.add_argument("--show", action="store_true",
                    help="实时显示窗口（摄像头/视频时）")
    ap.add_argument("--project", default="output/runs/detect")
    ap.add_argument("--name", default="test")
    args = ap.parse_args()

    print(f"[INFO] 加载模型: {args.weights}")
    model = YOLO(args.weights)

    # 摄像头用数字
    source = args.source
    try:
        source = int(source)
    except ValueError:
        pass

    model.predict(
        source=source,
        conf=args.conf,
        imgsz=args.imgsz,
        device=args.device,
        save=args.save,
        show=args.show,
        project=os.path.abspath(args.project),
        name=args.name,
        verbose=True,
    )
    print("[DONE] 推理完成")


if __name__ == "__main__":
    main()
