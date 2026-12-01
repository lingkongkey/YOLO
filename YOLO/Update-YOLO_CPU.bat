@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Update YOLO_CPU Python, scripts and models
rem Place this file next to the exe or in the YOLO directory. Target is tools\YOLO_CPU.
rem Modified for mainland-China network: GitHub proxy fallback, PyPI mirror, PyTorch mirror.

set "SCRIPT_DIR=%~dp0"
rem Support two layouts: BAT next to the exe, or BAT in the repository root.
if exist "%SCRIPT_DIR%x64\Release" (
    set "CPU_DIR=%SCRIPT_DIR%x64\Release\tools\YOLO_CPU"
) else (
    set "CPU_DIR=%SCRIPT_DIR%tools\YOLO_CPU"
)
set "PYTHON_DIR=%CPU_DIR%\python"
set "PYTHON_EXE=%PYTHON_DIR%\python.exe"
set "PYTHON_VERSION=3.10.11"
set "PYTHON_URL=https://mirrors.huaweicloud.com/python/%PYTHON_VERSION%/python-%PYTHON_VERSION%-embed-amd64.zip"
set "GET_PIP_URL=https://bootstrap.pypa.io/get-pip.py"
set "PIP_INDEX=https://pypi.tuna.tsinghua.edu.cn/simple"
set "PYTORCH_INDEX=https://mirrors.tuna.tsinghua.edu.cn/pytorch-wheels/cpu"
set "REPO=lingkongkey/YOLO"
set "BRANCH=main"
rem GitHub release asset base, proxies are tried in order in :DownloadModel
set "MODEL_BASE_1=https://gh-proxy.com/https://github.com/ultralytics/assets/releases/download/v8.3.0"
set "MODEL_BASE_2=https://ghfast.top/https://github.com/ultralytics/assets/releases/download/v8.3.0"
set "MODEL_BASE_3=https://ghproxy.net/https://github.com/ultralytics/assets/releases/download/v8.3.0"
set "EXIT_CODE=0"

pushd "%SCRIPT_DIR%"
echo [DIR] %CPU_DIR%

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

if not exist "%CPU_DIR%\scripts" mkdir "%CPU_DIR%\scripts"
if not exist "%CPU_DIR%\models" mkdir "%CPU_DIR%\models"

set "WORK_DIR=%TEMP%\YOLO_CPU_sync_%RANDOM%_%RANDOM%"
set "ZIP_FILE=%WORK_DIR%\source.zip"
set "EXTRACT_DIR=%WORK_DIR%\source"
mkdir "%EXTRACT_DIR%"
if errorlevel 1 (
    echo [ERROR] Cannot create temporary directory: %WORK_DIR%
    set "EXIT_CODE=1"
    goto Finish
)

echo [DOWNLOAD] %REPO% branch %BRANCH%
call :DownloadSource
if errorlevel 1 (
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

echo [SYNC] YOLO\scripts to YOLO_CPU\scripts
robocopy "%SOURCE_ROOT%\YOLO\scripts" "%CPU_DIR%\scripts" /E /R:2 /W:2 /XD "__pycache__" /XF "*.pyc" "*.pyo" /NFL /NDL /NJH /NJS /NP
if errorlevel 8 (
    echo [ERROR] Failed to synchronize scripts.
    set "EXIT_CODE=1"
    goto Finish
)
if exist "%CPU_DIR%\scripts\__pycache__" rd /s /q "%CPU_DIR%\scripts\__pycache__"

rem The repository contains scripts only. All model weights come from Ultralytics.
for %%F in (yolo11n.pt yolo11s.pt yolov8n.pt yolov8s.pt) do (
    call :DownloadModel "%%~F"
    if errorlevel 1 (
        set "EXIT_CODE=1"
        goto Finish
    )
)

if not exist "%CPU_DIR%\scripts\train.py" (
    echo [ERROR] Verification failed: scripts\train.py is missing.
    set "EXIT_CODE=1"
    goto Finish
)

call :SetupPython
if errorlevel 1 (
    set "EXIT_CODE=1"
    goto Finish
)

echo [OK] Python, scripts and models are up to date in:
echo      %CPU_DIR%
goto Finish


:SetupPython
rem Fast path: imports work AND the legacy-CPU polars build is installed
if exist "%PYTHON_EXE%" (
    "%PYTHON_EXE%" -c "import torch, torchvision, ultralytics, cv2, numpy, mss, onnx, onnxsim, ncnn, pnnx" >nul 2>&1
    if not errorlevel 1 (
        "%PYTHON_EXE%" -m pip show polars-lts-cpu >nul 2>&1
        if not errorlevel 1 (
            "%PYTHON_EXE%" -m pip show polars >nul 2>&1
            if errorlevel 1 (
                echo [SKIP] Python environment is already complete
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
    echo [WARN] Huawei mirror failed, falling back to official python.org
    curl.exe -fL --retry 3 --connect-timeout 30 -o "%PYTHON_ZIP%" "https://www.python.org/ftp/python/%PYTHON_VERSION%/python-%PYTHON_VERSION%-embed-amd64.zip"
    if errorlevel 1 (
        echo [ERROR] Failed to download the official Python runtime.
        exit /b 1
    )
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

rem Point pip at a mainland mirror for all subsequent packages
"%PYTHON_EXE%" -m pip config set global.index-url "%PIP_INDEX%"
"%PYTHON_EXE%" -m pip config set global.trusted-host pypi.tuna.tsinghua.edu.cn

echo [SETUP] Installing CPU PyTorch
"%PYTHON_EXE%" -m pip install --disable-pip-version-check --only-binary=:all: torch torchvision --index-url "%PYTORCH_INDEX%"
if errorlevel 1 (
    echo [WARN] Tsinghua pytorch mirror failed, falling back to official PyTorch CPU index
    "%PYTHON_EXE%" -m pip install --disable-pip-version-check --only-binary=:all: torch torchvision --index-url "https://download.pytorch.org/whl/cpu"
    if errorlevel 1 (
        echo [ERROR] Failed to install CPU PyTorch.
        exit /b 1
    )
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

"%PYTHON_EXE%" -c "import torch, torchvision, ultralytics, cv2, numpy, mss, onnx, onnxsim, ncnn, pnnx; import polars as pl; pl.read_csv(b'epoch,loss\n1,0.5\n', infer_schema_length=None); print('Python runtime verified; torch=' + torch.__version__ + ', ultralytics=' + ultralytics.__version__ + ', polars=' + pl.__version__)"
if errorlevel 1 (
    echo [ERROR] Python dependency verification failed.
    exit /b 1
)
exit /b 0


:DownloadSource
rem Try proxies in order, then direct codeload as last resort.
set "SRC_URL_1=https://gh-proxy.com/https://codeload.github.com/%REPO%/zip/refs/heads/%BRANCH%"
set "SRC_URL_2=https://ghfast.top/https://codeload.github.com/%REPO%/zip/refs/heads/%BRANCH%"
set "SRC_URL_3=https://ghproxy.net/https://codeload.github.com/%REPO%/zip/refs/heads/%BRANCH%"
set "SRC_URL_4=https://codeload.github.com/%REPO%/zip/refs/heads/%BRANCH%"

call :TrySource "%SRC_URL_1%" && exit /b 0
call :TrySource "%SRC_URL_2%" && exit /b 0
call :TrySource "%SRC_URL_3%" && exit /b 0
call :TrySource "%SRC_URL_4%" && exit /b 0
exit /b 1

:TrySource
curl.exe -fL --retry 2 --connect-timeout 20 -o "%ZIP_FILE%" "%~1"
if errorlevel 1 exit /b 1
rem Reject empty / truncated archives
for %%F in ("%ZIP_FILE%") do if %%~zF LSS 10000 exit /b 1
exit /b 0


:DownloadModel
set "MODEL_FILE=%CPU_DIR%\models\%~1"
if exist "%MODEL_FILE%" (
    echo [SKIP] models\%~1 already exists
    exit /b 0
)
echo [DOWNLOAD] models\%~1
call :TryModel "%MODEL_BASE_1%" "%~1" && exit /b 0
call :TryModel "%MODEL_BASE_2%" "%~1" && exit /b 0
call :TryModel "%MODEL_BASE_3%" "%~1" && exit /b 1
exit /b 1

:TryModel
set "M_URL=%~1/%~2"
set "M_TMP=%CPU_DIR%\models\%~2.download"
if exist "%M_TMP%" del /q "%M_TMP%"
curl.exe -fL -C - --retry 3 --retry-delay 2 --connect-timeout 30 -o "%M_TMP%" "%M_URL%"
if errorlevel 1 exit /b 1
rem Smallest weight yolov8n.pt is ~6.2 MB; reject anything under 1 MB as a broken download
for %%F in ("%M_TMP%") do if %%~zF LSS 1000000 exit /b 1
move /y "%M_TMP%" "%MODEL_FILE%" >nul
if errorlevel 1 exit /b 1
exit /b 0


:Finish
if defined WORK_DIR if exist "%WORK_DIR%" rd /s /q "%WORK_DIR%"
popd
echo.
if not "%EXIT_CODE%"=="0" echo Update failed. See the error above.
if /i not "%~1"=="--no-pause" pause
exit /b %EXIT_CODE%
