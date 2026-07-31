((c-mode . ((flycheck-checker . c/c++-gcc)
	    (flycheck-c/c++-gcc-executable . "arm-none-eabi-gcc")
	    (flycheck-gcc-args . ("-mcpu=cortex-m4"))
	    (flycheck-gcc-definitions . ("STM32F415xx" "STM32F303x8" "STM32F071XB" "STM32F071RBTX"))
	    (flycheck-gcc-include-path . ("/home/OChicken/arm/CMSIS_6/CMSIS/Core/Include/"
					  "/home/OChicken/arm/cmsis-device-f0/Include"
					  "/home/OChicken/arm/cmsis-device-f3/Include"
					  "/home/OChicken/arm/cmsis-device-f4/Include"
					  "/home/OChicken/sca/cw-firmware-mcu/hal"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/driver/stm32f0/Inc/"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/driver/stm32f3/Inc/"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/driver/stm32f4/Inc/"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/mps2"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f0"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f3"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/stm32f4"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s/inc"
					  "/home/OChicken/sca/cw-firmware-mcu/hal/sam4s/inc/sam4s"
					  "/home/OChicken/sca/cw-firmware-mcu/simpleserial")))))
