@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Update YOLO_GPU Python, scripts and models

rem Place this file in the YOLO directory. Target is x64\Release\tools\YOLO_GPU.
rem The PyTorch CUDA build is chosen from the detected GPU compute capability
rem and the installed NVIDIA driver version.
set "SCRIPT_DIR=%~dp0"
set "GPU_DIR=%SCRIPT_DIR%x64\Release\tools\YOLO_GPU"
set "PYTHON_DIR=%GPU_DIR%\python"
set "PYTHON_EXE=%PYTHON_DIR%\python.exe"
set "PYTHON_VERSION=3.10.11"
set "PYTHON_URL=https://www.python.org/ftp/python/3.10.11/python-3.10.11-embed-amd64.zip"
set "GET_PIP_URL=https://bootstrap.pypa.io/get-pip.py"
set "PYTORCH_BASE=https://download.pytorch.org/whl"
set "REPO=lingkongkey/YOLO"
set "BRANCH=main"
set "MODEL_BASE=https://github.com/ultralytics/assets/releases/download/v8.3.0"
set "EXIT_CODE=0"

pushd "%SCRIPT_DIR%"

echo [DIR] %GPU_DIR%

where curl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] curl.exe was not found. Use Windows 10/11 or install curl.
    set "EXIT_CODE=1"
    goto Finish
)

where tar.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] tar.exe was not found. Cannot extract the GitHub archive.
    set "EXIT_CODE=1"
    goto Finish
)

rem ---------- detect the GPU before downloading anything ----------
set "NVSMI=nvidia-smi"
where nvidia-smi >nul 2>&1
if errorlevel 1 (
    if exist "%SystemRoot%\System32\nvidia-smi.exe" (
        set "NVSMI=%SystemRoot%\System32\nvidia-smi.exe"
    ) else (
        echo [ERROR] nvidia-smi was not found. Install the NVIDIA driver first.
        set "EXIT_CODE=1"
        goto Finish
    )
)

set "GPU_NAME="
set "GPU_DRIVER="
set "GPU_CC="
for /f "usebackq delims=" %%A in (`%NVSMI% --query-gpu^=name --format^=csv^,noheader`) do if not defined GPU_NAME set "GPU_NAME=%%A"
for /f "usebackq delims=" %%A in (`%NVSMI% --query-gpu^=driver_version --format^=csv^,noheader`) do if not defined GPU_DRIVER set "GPU_DRIVER=%%A"
for /f "usebackq delims=" %%A in (`%NVSMI% --query-gpu^=compute_cap --format^=csv^,noheader`) do if not defined GPU_CC set "GPU_CC=%%A"

for /f "tokens=1 delims=." %%A in ("%GPU_DRIVER%") do set /a DRV_MAJOR=%%A
if not defined DRV_MAJOR set /a DRV_MAJOR=0

for /f "tokens=1 delims=." %%A in ("%GPU_CC%") do set /a CC_MAJOR=%%A
if not defined CC_MAJOR set /a CC_MAJOR=0

echo [GPU] %GPU_NAME%
echo [GPU] driver %GPU_DRIVER% (major %DRV_MAJOR%), compute capability %GPU_CC%

rem ---------- pick the CUDA wheel index ----------
rem Maxwell / Pascal / older cards: cu126 keeps sm_50-sm_61 kernels, cu118 is the last-resort fallback.
rem Turing and newer: prefer the newest CUDA build the driver can run.
set "INDEX_CHAIN="
if defined GPU_CUDA_INDEX (
    set "INDEX_CHAIN=%GPU_CUDA_INDEX% cu126 cu118"
    goto PickIndex
)
if %DRV_MAJOR% LSS 525 (
    set "INDEX_CHAIN=cu118"
    goto PickIndex
)
if %CC_MAJOR% LSS 7 (
    set "INDEX_CHAIN=cu126 cu121 cu118"
    goto PickIndex
)
if %DRV_MAJOR% GEQ 570 (
    set "INDEX_CHAIN=cu128 cu126 cu121 cu118"
    goto PickIndex
)
set "INDEX_CHAIN=cu126 cu121 cu118"

:PickIndex
set "TORCH_INDEX_NAME="
for %%I in (%INDEX_CHAIN%) do (
    if not defined TORCH_INDEX_NAME (
        call :ProbeIndex %%I
        if not errorlevel 1 set "TORCH_INDEX_NAME=%%I"
    )
)
if not defined TORCH_INDEX_NAME (
    echo [ERROR] No PyTorch CUDA wheel for Python 3.10 was found for: %INDEX_CHAIN%
    echo         Check your network, or set GPU_CUDA_INDEX=cu126 before running.
    set "EXIT_CODE=1"
    goto Finish
)
set "TORCH_INDEX=%PYTORCH_BASE%/%TORCH_INDEX_NAME%"
echo [GPU] PyTorch index: %TORCH_INDEX%

if not exist "%GPU_DIR%\scripts" mkdir "%GPU_DIR%\scripts"
if not exist "%GPU_DIR%\models" mkdir "%GPU_DIR%\models"

set "WORK_DIR=%TEMP%\YOLO_GPU_sync_%RANDOM%_%RANDOM%"
set "ZIP_FILE=%WORK_DIR%\source.zip"
set "EXTRACT_DIR=%WORK_DIR%\source"
mkdir "%EXTRACT_DIR%"
if errorlevel 1 (
    echo [ERROR] Cannot create temporary directory: %WORK_DIR%
    set "EXIT_CODE=1"
    goto Finish
)

echo [DOWNLOAD] %REPO% branch %BRANCH%
curl.exe -fL --retry 3 --connect-timeout 30 -o "%ZIP_FILE%" "https://codeload.github.com/%REPO%/zip/refs/heads/%BRANCH%"
if errorlevel 1 (
    echo [ERROR] Failed to download the GitHub source archive.
    set "EXIT_CODE=1"
    goto Finish
)

tar.exe -xf "%ZIP_FILE%" -C "%EXTRACT_DIR%"
if errorlevel 1 (
    echo [ERROR] Failed to extract the GitHub source archive.
    set "EXIT_CODE=1"
    goto Finish
)

set "SOURCE_ROOT="
for /d %%D in ("%EXTRACT_DIR%\*") do (
    if exist "%%~fD\YOLO\scripts" set "SOURCE_ROOT=%%~fD"
)
if not defined SOURCE_ROOT (
    echo [ERROR] YOLO\scripts was not found in the source archive.
    set "EXIT_CODE=1"
    goto Finish
)

echo [SYNC] YOLO\scripts to YOLO_GPU\scripts
robocopy "%SOURCE_ROOT%\YOLO\scripts" "%GPU_DIR%\scripts" /E /R:2 /W:2 /XD "__pycache__" /XF "*.pyc" "*.pyo" /NFL /NDL /NJH /NJS /NP
if errorlevel 8 (
    echo [ERROR] Failed to synchronize scripts.
    set "EXIT_CODE=1"
    goto Finish
)

if exist "%GPU_DIR%\scripts\__pycache__" rd /s /q "%GPU_DIR%\scripts\__pycache__"

rem The repository contains scripts only. All model weights come from Ultralytics.
for %%F in (yolo11n.pt yolo11s.pt yolov8n.pt yolov8s.pt) do (
    call :DownloadModel "%%~F"
    if errorlevel 1 (
        set "EXIT_CODE=1"
        goto Finish
    )
)

if not exist "%GPU_DIR%\scripts\train.py" (
    echo [ERROR] Verification failed: scripts\train.py is missing.
    set "EXIT_CODE=1"
    goto Finish
)

call :SetupPython
if errorlevel 1 (
    set "EXIT_CODE=1"
    goto Finish
)

echo [OK] GPU environment, scripts and models are up to date in:
echo      %GPU_DIR%
echo      %GPU_NAME% / %TORCH_INDEX_NAME%
goto Finish

rem Probe one CUDA index for a CPython 3.10 Windows wheel.
:ProbeIndex
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "try { $c = (Invoke-WebRequest -UseBasicParsing -Uri ('https://download.pytorch.org/whl/' + '%1' + '/torch/') -TimeoutSec 60).Content; if ($c -match 'cp310-cp310-win_amd64') { exit 0 } else { exit 1 } } catch { exit 1 }"
exit /b %errorlevel%

:SetupPython
rem Fast path: imports work, CUDA is usable and the legacy-CPU polars build is installed
if exist "%PYTHON_EXE%" (
    "%PYTHON_EXE%" -c "import torch, torchvision, ultralytics, cv2, numpy, mss, onnx, onnxsim, ncnn, pnnx; assert torch.cuda.is_available(); torch.zeros(1, device='cuda'); torch.cuda.synchronize()" >nul 2>&1
    if not errorlevel 1 (
        "%PYTHON_EXE%" -m pip show polars-lts-cpu >nul 2>&1
        if not errorlevel 1 (
            "%PYTHON_EXE%" -m pip show polars >nul 2>&1
            if errorlevel 1 (
                echo [SKIP] GPU environment is already complete
                exit /b 0
            )
        )
    )
)

set "PYTHON_ZIP=%WORK_DIR%\python-embed.zip"
set "GET_PIP=%WORK_DIR%\get-pip.py"

if exist "%PYTHON_EXE%" goto InstallDeps

echo [SETUP] Python %PYTHON_VERSION% runtime

powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri $env:PYTHON_URL -OutFile $env:PYTHON_ZIP -UseBasicParsing -TimeoutSec 300"
if errorlevel 1 (
    echo [ERROR] Failed to download the official Python runtime.
    exit /b 1
)

if not exist "%PYTHON_DIR%" mkdir "%PYTHON_DIR%"
tar.exe -xf "%PYTHON_ZIP%" -C "%PYTHON_DIR%"
if errorlevel 1 (
    echo [ERROR] Failed to extract the Python runtime.
    exit /b 1
)

(
    echo python310.zip
    echo .
    echo Lib\site-packages
    echo import site
) > "%PYTHON_DIR%\python310._pth"
if not exist "%PYTHON_DIR%\Lib\site-packages" mkdir "%PYTHON_DIR%\Lib\site-packages"

:InstallDeps
"%PYTHON_EXE%" -m pip --version >nul 2>&1
if errorlevel 1 (
    curl.exe -fL --retry 5 --retry-delay 2 --connect-timeout 60 -o "%GET_PIP%" "%GET_PIP_URL%"
    if errorlevel 1 (
        echo [ERROR] Failed to download get-pip.py.
        exit /b 1
    )
    "%PYTHON_EXE%" "%GET_PIP%" --no-warn-script-location
    if errorlevel 1 (
        echo [ERROR] Failed to install pip.
        exit /b 1
    )
)

echo [SETUP] Installing PyTorch %TORCH_INDEX_NAME% for %GPU_NAME%
"%PYTHON_EXE%" -m pip install --disable-pip-version-check --index-url "%TORCH_INDEX%" torch torchvision
if errorlevel 1 (
    echo [ERROR] Failed to install PyTorch %TORCH_INDEX_NAME%.
    exit /b 1
)

echo [SETUP] Installing YOLO runtime dependencies
"%PYTHON_EXE%" -m pip install --disable-pip-version-check --only-binary=:all: labelImg mss ncnn onnx onnxsim opencv-python pnnx ultralytics
if errorlevel 1 (
    echo [ERROR] Failed to install YOLO runtime dependencies.
    exit /b 1
)

rem polars 2.x needs AVX2/FMA and crashes on older CPUs (e.g. Xeon E5 v1/v2).
rem ultralytics uses polars when reading results.csv, so always use polars-lts-cpu.
echo [SETUP] Replacing polars with polars-lts-cpu
"%PYTHON_EXE%" -m pip uninstall -y polars polars-runtime-32 polars-runtime-64 >nul 2>&1
"%PYTHON_EXE%" -m pip install --disable-pip-version-check --only-binary=:all: polars-lts-cpu
if errorlevel 1 (
    echo [ERROR] Failed to install polars-lts-cpu.
    exit /b 1
)

"%PYTHON_EXE%" -c "import torch, torchvision, ultralytics, cv2, numpy, mss, onnx, onnxsim, ncnn, pnnx; import polars as pl; assert torch.cuda.is_available(), 'CUDA not available'; cap = torch.cuda.get_device_capability(0); arch = 'sm_' + str(cap[0]) + str(cap[1]); names = torch.cuda.get_arch_list(); assert arch in names, 'GPU arch ' + arch + ' not in wheel: ' + str(names); torch.randn(512, 512, device='cuda').mm(torch.randn(512, 512, device='cuda')); torch.cuda.synchronize(); pl.read_csv(b'epoch,loss\n1,0.5\n', infer_schema_length=None); print('GPU runtime verified; ' + torch.cuda.get_device_name(0) + ' ' + arch + ', torch=' + torch.__version__ + ', polars=' + pl.__version__)"
if errorlevel 1 (
    echo [ERROR] GPU verification failed.
    echo         If the message mentions an unsupported GPU arch, the selected CUDA
    echo         build has no kernels for this card. Rerun with a different index, e.g.:
    echo             set GPU_CUDA_INDEX=cu118
    echo             Update-YOLO_GPU.bat
    exit /b 1
)
exit /b 0

:DownloadModel
if exist "%GPU_DIR%\models\%~1" (
    echo [SKIP] models\%~1 already exists
    exit /b 0
)

echo [DOWNLOAD] models\%~1
curl.exe -fL -C - --retry 5 --retry-delay 2 --connect-timeout 60 -o "%GPU_DIR%\models\%~1.download" "%MODEL_BASE%/%~1"
if errorlevel 1 (
    echo [ERROR] Failed to download %~1. The .download file is kept for resuming.
    exit /b 1
)

move /y "%GPU_DIR%\models\%~1.download" "%GPU_DIR%\models\%~1" >nul
if errorlevel 1 (
    echo [ERROR] Failed to save models\%~1.
    exit /b 1
)
exit /b 0

:Finish
if defined WORK_DIR if exist "%WORK_DIR%" rd /s /q "%WORK_DIR%"
popd
echo.
if not "%EXIT_CODE%"=="0" echo Update failed. See the error above.
if /i not "%~1"=="--no-pause" pause
exit /b %EXIT_CODE%
