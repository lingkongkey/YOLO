# -*- coding: utf-8 -*-
"""
导出 YOLO 模型为指定部署格式
用法:
    python export_model.py --weights best.pt --format ncnn
    python export_model.py --weights best.pt --format onnx --imgsz 640
    python export_model.py --weights best.pt --format torchscript --quantize 16

格式说明:
    ncnn        —— ncnn 推理库（param + bin），Windows C++ 推理首选
    onnx        —— ONNX Runtime / OpenCV DNN / ORT 通用格式
    torchscript —— PyTorch JIT 脚本格式（.pt）
    engine      —— TensorRT 引擎（.engine，需要 TensorRT + 有 N 卡）
    pb          —— TensorFlow 图（需要 tf2onnx）
    tflite      —— TensorFlow Lite（移动端部署）
    openvino    —— Intel OpenVINO 部署
    imx         —— NXP i.MX（需要 eIQ toolkit）
    rknn        —— Rockchip NPU（需要 rknn-toolkit2）
    armnn       —— ARM NN
    webpalm     —— WebGPU / WebNN
"""
import argparse
import os
import sys

from ultralytics import YOLO


SUPPORTED_FORMATS = [
    ("ncnn",        "ncnn 推理库 (C++/Windows 首选)"),
    ("onnx",        "ONNX Runtime / OpenCV DNN"),
    ("torchscript", "PyTorch JIT 脚本"),
    ("engine",      "TensorRT (.engine, 需 N 卡 + TensorRT)"),
    ("pb",          "TensorFlow 图 (.pb, 需 tf2onnx)"),
    ("tflite",      "TensorFlow Lite (移动端)"),
    ("openvino",    "Intel OpenVINO"),
    ("webpalm",     "WebGPU / WebNN"),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--weights", required=True, help=".pt 权重路径")
    ap.add_argument("--format", default="ncnn",
                    choices=[f for f, _ in SUPPORTED_FORMATS],
                    help="导出格式")
    ap.add_argument("--imgsz", type=int, default=640)
    ap.add_argument("--quantize", type=int, default=None,
                    help="量化精度: 16=FP16, 8=INT8, None=FP32")
    ap.add_argument("--half", action="store_true", default=False,
                    help="FP16 半精度（等价于 --quantize 16）")
    ap.add_argument("--simplify", action="store_true", default=True,
                    help="简化 ONNX 图（ncnn/engine 转换时强烈建议开启）")
    ap.add_argument("--dynamic", action="store_true", default=False,
                    help="支持动态输入尺寸（ONNX/TensorRT）")
    args = ap.parse_args()

    wpath = os.path.abspath(args.weights)
    if not os.path.isfile(wpath):
        print(f"[ERROR] 权重不存在: {wpath}")
        sys.exit(1)

    print(f"[INFO] 加载模型: {wpath}")
    model = YOLO(wpath)

    export_kwargs = dict(
        format=args.format,
        imgsz=args.imgsz,
        simplify=args.simplify,
        half=(args.quantize == 16 or args.half),
        dynamic=args.dynamic,
    )
    if args.quantize == 8:
        export_kwargs["int8"] = True

    fmt_desc = dict(SUPPORTED_FORMATS).get(args.format, args.format)
    print(f"[INFO] 开始导出: format={args.format} ({fmt_desc}), imgsz={args.imgsz} ...")
    print(f"[INFO] kwargs = {export_kwargs}")

    try:
        export_path = model.export(**export_kwargs)
    except ImportError as e:
        print(f"[ERROR] 缺少依赖库，无法导出 {args.format}: {e}")
        print("        请用 pip 安装对应库，例如:")
        if args.format in ("engine",):
            print("          pip install tensorrt onnxsim")
        elif args.format in ("tflite", "pb"):
            print("          pip install tensorflow tf2onnx")
        elif args.format == "openvino":
            print("          pip install openvino")
        elif args.format == "ncnn":
            print("          pip install onnx onnxsim")
        sys.exit(2)
    except Exception as e:
        print(f"[ERROR] 导出 {args.format} 失败: {type(e).__name__}: {e}")
        sys.exit(3)

    print(f"[DONE] 导出成功: {export_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
