$ErrorActionPreference = "Stop"
$ArmClang = "D:\Dev\Keil_v5\ARM\ARMCLANG\bin\armclang.exe"
$ArmLink  = "D:\Dev\Keil_v5\ARM\ARMCLANG\bin\armlink.exe"
$FromElf  = "D:\Dev\Keil_v5\ARM\ARMCLANG\bin\fromelf.exe"
$CmsisInc1 = "D:\Dev\STM32Cube\Repository\STM32Cube_FW_F1_V1.8.7\Drivers\CMSIS\Device\ST\STM32F1xx\Include"
$CmsisInc2 = "D:\Dev\STM32Cube\Repository\STM32Cube_FW_F1_V1.8.7\Drivers\CMSIS\Include"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $Root "build"
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

& $ArmClang --target=arm-arm-none-eabi -mcpu=cortex-m3 -mthumb -O2 -Wall -Wextra `
  -DSTM32F103xB -I"$CmsisInc1" -I"$CmsisInc2" `
  -c "$Root\main.c" -o "$BuildDir\main.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $ArmLink --scatter="$Root\link.sct" --entry=Reset_Handler --info=totals `
  "$BuildDir\main.o" -o "$BuildDir\hardware_selftest.axf"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $FromElf --i32 --output="$BuildDir\hardware_selftest.hex" "$BuildDir\hardware_selftest.axf"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $FromElf --bin --output="$BuildDir\hardware_selftest.bin" "$BuildDir\hardware_selftest.axf"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Build OK -> $BuildDir\hardware_selftest.hex"
