((c-mode
  . ((flycheck-clang-args
      . ("--target=arm-none-eabi"
         "-mcpu=cortex-m4"
         "-mthumb"
         "--sysroot=/usr/arm-none-eabi"))
     (flycheck-clang-definitions
      . ("STM32F415xx"
         "STM32F303x8"
         "STM32F071XB"
         "STM32F071RBTX"
         "PQCLEAN_NAMESPACE=PQCLEAN_HQC128_CLEAN"))
     (flycheck-clang-include-path
      . ("/home/OChicken/sca/cw-firmware-mcu/CMSIS_6/CMSIS/Core/Include/"
         "/home/OChicken/sca/cw-firmware-mcu/cmsis-device-f3/Include/"
         "/home/OChicken/sca/cw-firmware-mcu/cmsis-device-f4/Include/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/driver/stm32f3/Inc/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/driver/stm32f4/Inc/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/mps2/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f0/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f3/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f4/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s/inc/"
         "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s/inc/sam4s/"
         "/home/OChicken/sca/cw-firmware-mcu/simpleserial/"
         "/home/OChicken/sca/cw-firmware-mcu/tracewhisperer/"
	 "/home/OChicken/sca/cw-firmware-mcu/tracewhisperer/"
	 "PQClean/common/"
	 "PQClean/crypto_sign/ml-dsa-44/clean/"
         "PQClean/crypto_kem/hqc-128/clean/")))))
