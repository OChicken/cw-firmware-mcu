# ChipWhisperer firmware mcu

The hal facilities of https://github.com/newaetech/chipwhisperer/firmware/mcu

Currently only guarantee support stm32f4.

Some function interfaces are heavily modified. Use it at your own risk.

## Step 1: Prepare your own CMSIS

```shell
cd
mkdir arm && cd $_
git clone https://github.com/ARM-software/CMSIS_6.git
git clone https://github.com/STMicroelectronics/cmsis-device-f3.git
git clone https://github.com/STMicroelectronics/cmsis-device-f4.git
```

## Step 2: Continue the build 🙂
