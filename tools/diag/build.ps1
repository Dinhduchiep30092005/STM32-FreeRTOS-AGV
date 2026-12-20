# Build the diagnostic firmware with the STM32Cube extension toolchain.
# Output: tools/diag/build/diag.elf and diag.bin
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$gcc = Get-ChildItem "$env:LOCALAPPDATA\stm32cube\bundles\gnu-tools-for-stm32" -Recurse -Filter arm-none-eabi-gcc.exe |
       Select-Object -First 1 -ExpandProperty FullName
$bin = Split-Path $gcc
New-Item -ItemType Directory -Force "$here\build" | Out-Null
& $gcc "-mcpu=cortex-m3" "-mthumb" "-Os" "-g" "-ffunction-sections" "-Wall" "-nostdlib" "-nostartfiles" `
       "-T" "$here\diag.ld" "-Wl,--gc-sections" "-o" "$here\build\diag.elf" "$here\diag.c"
if ($LASTEXITCODE -ne 0) { throw "build failed" }
& "$bin\arm-none-eabi-objcopy.exe" -O binary "$here\build\diag.elf" "$here\build\diag.bin"
& "$bin\arm-none-eabi-size.exe" "$here\build\diag.elf"
