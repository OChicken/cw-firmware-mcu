import os
import time
import sys
import chipwhisperer as cw
from setup_generic import hardware_setup, scope_reset

if __name__ == '__main__':
    PLATFORM = 'CW308_STM32F3'
    scope, target = hardware_setup(PLATFORM, sys.argv[1], True)

    scope_reset(scope, PLATFORM)
    print(target.read())

    scope.dis()
    target.dis()
