$ErrorActionPreference = "Stop"

$gcc     = "C:\msys64\mingw64\bin\arm-none-eabi-gcc.exe"
$objcopy = "C:\msys64\mingw64\bin\arm-none-eabi-objcopy.exe"
$size    = "C:\msys64\mingw64\bin\arm-none-eabi-size.exe"

$cube    = "$env:USERPROFILE\STM32Cube\Repository\STM32Cube_FW_F0_V1.11.5"
$proj    = $PSScriptRoot
$outDir  = "$proj\build"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$incs = @(
    "-I$proj\Inc"
    "-I$cube\Drivers\CMSIS\Device\ST\STM32F0xx\Include"
    "-I$cube\Drivers\CMSIS\Include"
    "-I$cube\Drivers\STM32F0xx_HAL_Driver\Inc"
    "-I$cube\Drivers\BSP\STM32F0xx-Nucleo"
    "-I$cube\Middlewares\Third_Party\FreeRTOS\Source\include"
    "-I$cube\Middlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS"
    "-I$cube\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM0"
)

$defs = @(
    "-DSTM32F030x8"
    "-DUSE_HAL_DRIVER"
    "-DUSE_STM32F0XX_NUCLEO"
)

$cflags = @("-mcpu=cortex-m0", "-mthumb", "-Og", "-g3", "-Wall", "-ffunction-sections", "-fdata-sections") + $defs + $incs

$srcs = @(
    "$proj\Src\main.c"
    "$proj\Src\stm32_flash.c"
    "$proj\Src\stm32f0xx_it.c"
    "$proj\Src\stm32f0xx_hal_timebase_tim.c"
    "$proj\Src\system_stm32f0xx.c"
    "$cube\Drivers\BSP\STM32F0xx-Nucleo\stm32f0xx_nucleo.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_cortex.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_rcc.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_rcc_ex.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_gpio.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_tim.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_tim_ex.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_pwr.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_pwr_ex.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_flash.c"
    "$cube\Drivers\STM32F0xx_HAL_Driver\Src\stm32f0xx_hal_flash_ex.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\list.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\queue.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\tasks.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\timers.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\CMSIS_RTOS\cmsis_os.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\portable\MemMang\heap_4.c"
    "$cube\Middlewares\Third_Party\FreeRTOS\Source\portable\GCC\ARM_CM0\port.c"
)

$objs = @()
foreach ($s in $srcs) {
    $obj = "$outDir\$([IO.Path]::GetFileNameWithoutExtension($s)).o"
    & $gcc @cflags -c $s -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Failed compiling $s" }
    $objs += $obj
}

$startupObj = "$outDir\startup_stm32f030x8.o"
& $gcc -mcpu=cortex-m0 -mthumb -x assembler-with-cpp -c "$proj\startup_stm32f030x8.s" -o $startupObj
if ($LASTEXITCODE -ne 0) { throw "Failed assembling startup" }
$objs += $startupObj

$ldflags = @(
    "-mcpu=cortex-m0", "-mthumb",
    "-T$proj\STM32F030R8Tx_FLASH.ld",
    "-Wl,--gc-sections",
    "-specs=nano.specs", "-specs=nosys.specs",
    "-Wl,-Map=$outDir\door_lock.map"
)

& $gcc @ldflags @objs -o "$outDir\door_lock.elf"
if ($LASTEXITCODE -ne 0) { throw "Link failed" }

& $objcopy -O binary "$outDir\door_lock.elf" "$outDir\door_lock.bin"
if ($LASTEXITCODE -ne 0) { throw "Objcopy failed" }

& $size "$outDir\door_lock.elf"
