# 编译与构建

本文档说明如何从源码构建 **YOLO 综合工具**（MFC 多页面 DLL 架构），以及如何打包分发。

## 1. 架构概述

- 主程序 `YOLO.vcxproj` 生成 `YOLO综合工具.exe`，负责主窗口、菜单（`IDR_MAINFRAME`）和共享状态（图片列表、权重列表、配置、GPU 环境）。
- 四个页面各自编译为独立 DLL，由主程序在运行时从 `<exe>\tools` 加载：
  - `capture` → 截图
  - `page_annotate` → 标注
  - `page_train` → 训练 / 导出
  - `page_test` → 验证（ncnn 推理）
- 页面与 exe 之间只通过 `HostApi`（标准 C 接口）交互，页面侧由 `PageDll/PageHostBridge` 桥接访问共享数据。

## 2. 环境要求

| 项目 | 要求 |
| --- | --- |
| 操作系统 | Windows 10 / 11 x64 |
| IDE | Visual Studio 2019（平台工具集 **v142**） |
| 工作负载 | 使用 C++ 的桌面开发 |
| 必需组件 | 适用于 v142 的 C++ MFC（x86 和 x64）、Windows 10 SDK |
| 字符集 / 运行库 | Unicode、MFC 静态、CRT 静态（Release 为 `/MT`），所有子项目必须一致 |

不需要在本机安装 Python、CUDA 或显卡驱动，训练 / 导出 / 验证均使用随包分发的绿色运行环境。

## 3. 目录结构

```
YOLO/
  YOLO.sln                  解决方案（5 个项目）
  YOLO.vcxproj              主程序 exe
  capture/                  截图页面 DLL
  page_annotate/            标注页面 DLL
  page_train/               训练页面 DLL
  page_test/                验证页面 DLL
  PageDll/                  页面与 exe 的桥接层
  scripts/                  自写 Python 脚本源码（绿色包 scripts 的源文件）
  Update-YOLO_CPU.bat       绿色运行包拉取脚本，见 4.2
  Update-YOLO_GPU.bat       GPU 增强包拉取脚本（按显卡自动选 CUDA），见 4.2
  c++/
    include/                ncnn、OpenCV 头文件（已随仓库提供）
    lib/x64/                需自行放入 ncnn.lib、opencv_world4140.lib
    lib/x86/                Win32 构建时使用（同上）
  File/
    zlib/                   zlib 头文件
    lib/x64/zlib.lib        已随仓库提供
    lib/x86/zlib.lib        已随仓库提供
  res/                      图标、光标等资源
```

`c++/lib/x64`、`c++/lib/x86` 在仓库中用 `.gitkeep` 占位，大体积静态库不入库。

## 4. 编译前准备

### 4.1 放置 ncnn / OpenCV 静态库

将以下文件复制到对应目录（x64 构建只需要 x64 目录）：

```
YOLO/c++/lib/x64/ncnn.lib
YOLO/c++/lib/x64/opencv_world4140.lib
```

- 必须与 `c++/include` 中的头文件版本匹配：OpenCV 为 **4.14.0 world 静态库**，ncnn 为旧版扁平头文件布局（`net.h`、`mat.h` 直接位于 include 根目录）的静态库。
- 这两个库会被**静态链接**进 `page_test.dll`，运行时不需要 ncnn / OpenCV 的 DLL。
- zlib 静态库已随仓库提供，无需额外准备。

### 4.2 获取绿色运行包（训练 / 导出 / 验证需要，纯编译可跳过）

绿色包体积较大（**YOLO_CPU 约 1.26 GB，YOLO_GPU 约 6.4 GB**），不纳入 git 仓库，需要单独获取并部署到 exe 的 `tools` 目录。

> 注意：绿色包**不在源码仓库中**，脚本里也没有预先写死的有效地址。要直接拉取，必须先把绿色包 zip 发布到仓库 Release（见本节末尾“发布绿色包”），或者用 `-Url` / `-ArchivePath` 提供压缩包。

```
YOLO/x64/Release/tools/YOLO_CPU/     含 python.exe、scripts/export_model.py 等
YOLO/x64/Release/tools/YOLO_GPU/     GPU 训练环境（可选）
```

获取方式（三选一）：

**① 脚本自动拉取（推荐）**

仓库提供 `YOLO/Update-YOLO_CPU.bat`，双击运行即可自动完成：

```bat
:: 双击运行；加 --no-pause 可在脚本中无交互执行
YOLO\Update-YOLO_CPU.bat --no-pause
```

- 从 `lingkongkey/YOLO` 的 `main` 分支同步 `YOLO/scripts` 到 `tools/YOLO_CPU/scripts`，并清理 `__pycache__`。
- 从 Ultralytics 官方地址补齐 `models/` 下 `yolo11n.pt`、`yolo11s.pt`、`yolov8n.pt`、`yolov8s.pt`，支持断点续传。
- 下载官方 Python 3.10.11 嵌入式运行时，安装 CPU 版 PyTorch、Ultralytics、OpenCV、ONNX、NCNN、PNNX 等依赖。
- 强制使用 `polars-lts-cpu`：polars 2.x 需要 AVX2/FMA，在老 CPU（如 Xeon E5 v1/v2）上训练会以“非法指令”崩溃。
- 依赖已完整时再次运行会直接跳过环境安装，只做脚本同步与模型校验。

**GPU 增强包（可选，需 NVIDIA 显卡）**

双击 `YOLO/Update-YOLO_GPU.bat`，脚本先用 `nvidia-smi` 读取显卡型号、驱动版本和 compute capability，再自动选择匹配的 PyTorch CUDA 构建：

| 显卡 / 条件 | 优先 CUDA 构建（依次探测可用性） |
| --- | --- |
| Maxwell / Pascal（compute < 7，如 GTX 750 Ti） | cu126 → cu121 → cu118 |
| Turing 及更新，驱动 ≥ 570 | cu128 → cu126 → cu121 → cu118 |
| 驱动 < 525 | cu118 |

- 安装后会校验 `torch.cuda.is_available()`、显卡架构是否在 wheel 的 `get_arch_list()` 中，并实际执行一次 CUDA 矩阵乘。
- 需要强制指定版本时，先执行 `set GPU_CUDA_INDEX=cu118`，再运行脚本。
- `YOLO_GPU` 只保存 Python 运行环境；`scripts` 和 `models` 与 `YOLO_CPU` 共用，不重复同步或下载（请先运行过一次 `Update-YOLO_CPU.bat`）。

**② 手动下载解压**

将 zip 解压后，把 `YOLO_CPU`（及可选 `YOLO_GPU`）目录放到 `YOLO/x64/Release/tools/`，确保存在 `python/python.exe` 和 `scripts/train.py`。

**③ 直接拷贝现成环境**

从已有安装目录复制 `YOLO_CPU`、`YOLO_GPU` 到上述位置即可。

**发布绿色包（维护者操作，只需做一次）**

1. 把 `YOLO_CPU` 整个目录压缩为 `YOLO_CPU.zip`（右键 → 发送到 → 压缩文件夹，或 `Compress-Archive`）。
2. 打开 `https://github.com/lingkongkey/YOLO/releases` → **Draft a new release**，新建标签（如 `env-v1`），把 `YOLO_CPU.zip` 作为资产上传并发布。
3. 之后其他机器双击 `YOLO/Update-YOLO_CPU.bat`（或手动解压）即可自动部署，无需再填地址。

GPU 包体积较大，直接用 `Update-YOLO_GPU.bat` 在现场按显卡生成即可，无需上传 Release。

程序查找顺序为 `<exe>\tools\YOLO_CPU` → `<exe>\YOLO_CPU`，旧布局仍兼容。

## 5. 构建

### 使用 Visual Studio

1. 打开 `YOLO/YOLO.sln`。
2. 选择配置 **Release**、平台 **x64**。
3. 生成 → 生成解决方案（`Ctrl+Shift+B`）。

### 使用命令行

在仓库根目录执行（msbuild 需来自 VS2019 开发者命令行）：

```bat
msbuild YOLO\YOLO.sln /t:Build /p:Configuration=Release /p:Platform=x64 /m
```

> 当前仅验证 **Release x64**。Debug 配置需要 Debug 版 ncnn / OpenCV 库（如 `opencv_world4140d.lib`），未随项目提供，请勿用 Debug 作为验证配置。

## 6. 构建产物

```
YOLO/x64/Release/
  YOLO综合工具.exe
  tools/
    capture.dll
    page_annotate.dll
    page_train.dll
    page_test.dll
    app_config.ini          首次运行后生成，保存项目根目录、模型选择等配置
    YOLO_CPU/               绿色运行包（手动放入）
    YOLO_GPU/               绿色运行包（手动放入，可选）
```

四个页面 DLL 必须位于 exe 的 `tools` 子目录，否则页面无法加载。

## 7. 分发清单

分发时拷贝以下内容即可，无需安装开发环境：

- `YOLO综合工具.exe`
- `tools/` 下的四个页面 DLL
- `tools/YOLO_CPU`（及可选 `YOLO_GPU`）绿色运行包
- `vcomp140.dll`（OpenMP 运行库）或要求目标机器安装 **Visual C++ 2015–2022 x64 可再发行组件**

MFC / CRT 已静态链接，ncnn / OpenCV / zlib 已静态链入页面 DLL，均无需额外 DLL。

## 8. 常见问题

**LNK2001 / LNK2019：无法解析 ncnn 或 OpenCV 符号**
`c++/lib/x64` 下的静态库缺失或与头文件版本不匹配，按 4.1 检查。

**LNK2038：检测到 RuntimeLibrary 不匹配**
某个子项目的 CRT 被改动。exe 与全部页面 DLL 必须统一为静态 MT，禁止混用 `/MD`，否则跨模块释放内存会崩溃。

**页面打不开或提示缺少 DLL**
确认四个页面 DLL 已生成到 `<exe>\tools`，而不是 exe 同级目录。

**训练 / 导出提示找不到 python.exe 或 export_model.py**
绿色包未放到 `tools` 目录，或包内文件不完整，按 4.2 检查。

**资源文件中文乱码**
`.rc` 文件使用 GBK 编码保存，编辑时保持原编码，不要整体转为 UTF-8。

## 9. 二次开发约定

- 共享状态只保留在 exe 中，页面一律通过 `HostApi` 访问，不要在各 DLL 内再实现一份全局状态。
- 跨模块接口只使用 C 类型，禁止传递 `CString`、`CWnd*`、STL 容器等对象。
- 新增页面时同步修改：页面 DLL 输出目录（`<exe>\tools`）、主程序菜单 `IDR_MAINFRAME`、`HostApi` 接口。
