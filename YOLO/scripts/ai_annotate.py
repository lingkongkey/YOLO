# -*- coding: utf-8 -*-
"""ai_annotate.py: 调用 OpenAI 兼容视觉大模型给单张图片做目标检测标注。

与 YOLO_Tool 约定的输出协议（stdout, UTF-8，每行一条）：
  AI_SIZE <w> <h>                       原图尺寸（最先输出）
  AI_BOX <cx> <cy> <w> <h> <类别名>      YOLO 归一化坐标，类别名取剩余部分（可含空格）
  AI_EMPTY                              未检测到目标
  AI_ERROR <原因>                       失败（该图不写标签，下次运行会重试）

接口可配置：--base-url / --model 默认阿里 DashScope 兼容模式 + qwen-vl-max；
其它 OpenAI 兼容服务（智谱 glm-4v、OpenAI gpt-4o 等）只需改这两个参数，Key 通用。
"""

import argparse
import base64
import io
import json
import os
import sys
import urllib.error
import urllib.request


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--key", required=True, help="API Key")
    ap.add_argument("--img", required=True, help="单张图片路径")
    ap.add_argument("--classes-file", default="", help="已有类别文件（每行一个，UTF-8）")
    ap.add_argument("--base-url",
                    default="https://dashscope.aliyuncs.com/compatible-mode/v1",
                    help="OpenAI 兼容接口地址")
    ap.add_argument("--model", default="qwen-vl-max", help="视觉模型名")
    ap.add_argument("--max-side", type=int, default=1280, help="上传前最长边限制（省流量）")
    ap.add_argument("--jpeg-quality", type=int, default=85)
    ap.add_argument("--timeout", type=int, default=120)
    args = ap.parse_args()

    def fail(msg):
        print("AI_ERROR " + str(msg).replace("\n", " "), flush=True)
        sys.exit(1)

    if not os.path.isfile(args.img):
        fail("图片不存在: " + args.img)

    from PIL import Image
    try:
        im = Image.open(args.img).convert("RGB")
    except Exception as e:
        fail("图片打开失败: " + str(e))
    ow, oh = im.size
    print(f"AI_SIZE {ow} {oh}", flush=True)

    # 缩到 max-side 内并 JPEG 重编码 -> Base64，减少上传流量
    scale = min(1.0, args.max_side / float(max(ow, oh)))
    up = im if scale >= 1.0 else im.resize(
        (max(1, int(ow * scale)), max(1, int(oh * scale))), Image.BILINEAR)
    uw, uh = up.size
    buf = io.BytesIO()
    up.save(buf, "JPEG", quality=args.jpeg_quality)
    b64 = base64.b64encode(buf.getvalue()).decode("ascii")

    classes = []
    if args.classes_file and os.path.isfile(args.classes_file):
        with open(args.classes_file, encoding="utf-8") as f:
            classes = [ln.strip() for ln in f if ln.strip()]
    cls_hint = "、".join(classes) if classes else "（无）"

    # 强制输出格式：只输出 JSON 数组，坐标用归一化 cx,cy,w,h，方便直接解析处理
    prompt = (
        "你是目标检测标注员。请检测图片中所有清晰可见的目标。\n"
        "只输出一个 JSON 数组，禁止输出任何其它文字、解释或 markdown 代码块标记。格式：\n"
        '[{"class": "类别名", "bbox": [cx, cy, w, h]}]\n'
        "bbox 为归一化坐标（0~1 的小数）：cx,cy 是框中心，w,h 是框宽高，均相对图片宽/高。\n"
        f"类别优先从这些已有类别中选：{cls_hint}；若目标不属于任何已有类别，用简洁的中文名词命名。\n"
        "只标注确定存在的目标，不要猜测。没有目标时输出 []。"
    )

    payload = {
        "model": args.model,
        "temperature": 0,
        "messages": [{"role": "user", "content": [
            {"type": "text", "text": prompt},
            {"type": "image_url",
             "image_url": {"url": "data:image/jpeg;base64," + b64}},
        ]}],
    }
    req = urllib.request.Request(
        args.base_url.rstrip("/") + "/chat/completions",
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json",
                 "Authorization": "Bearer " + args.key},
        method="POST")
    try:
        with urllib.request.urlopen(req, timeout=args.timeout) as resp:
            data = json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", "replace")[:200]
        fail(f"HTTP {e.code}: {body}")
    except Exception as e:
        fail("请求失败: " + str(e))

    try:
        content = data["choices"][0]["message"]["content"]
    except Exception:
        fail("返回格式异常: " + json.dumps(data, ensure_ascii=False)[:200])

    # 从返回文本中提取 JSON 数组（模型可能裹了代码块标记，只取第一个 [ 到最后一个 ]）
    i, j = content.find("["), content.rfind("]")
    if i < 0 or j <= i:
        fail("未返回 JSON 数组: " + content[:150])
    try:
        arr = json.loads(content[i:j + 1])
    except Exception as e:
        fail("JSON 解析失败: " + str(e))
    if not isinstance(arr, list):
        fail("JSON 不是数组")

    boxes = []
    for it in arr:
        if not isinstance(it, dict):
            continue
        name = it.get("class") or it.get("name") or it.get("label")
        bb = it.get("bbox") or it.get("box")
        if not name or not isinstance(bb, list) or len(bb) != 4:
            continue
        try:
            cx, cy, bw, bh = (float(v) for v in bb)
        except (TypeError, ValueError):
            continue
        if max(abs(cx), abs(cy), abs(bw), abs(bh)) > 1.5:
            # 模型给了像素坐标：按上传图尺寸归一化（按约定的中心点格式处理）
            cx, bw = cx / uw, bw / uw
            cy, bh = cy / uh, bh / uh
        # 裁剪到合法范围
        x1 = min(max(cx - bw / 2, 0.0), 1.0)
        y1 = min(max(cy - bh / 2, 0.0), 1.0)
        x2 = min(max(cx + bw / 2, 0.0), 1.0)
        y2 = min(max(cy + bh / 2, 0.0), 1.0)
        if x2 - x1 < 0.002 or y2 - y1 < 0.002:
            continue
        boxes.append(((x1 + x2) / 2, (y1 + y2) / 2, x2 - x1, y2 - y1,
                      str(name).strip()))

    if not boxes:
        print("AI_EMPTY", flush=True)
        return
    for cx, cy, bw, bh, nm in boxes:
        print(f"AI_BOX {cx:.6f} {cy:.6f} {bw:.6f} {bh:.6f} {nm}", flush=True)


if __name__ == "__main__":
    main()
