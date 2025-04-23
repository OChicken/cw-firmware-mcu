# -*- coding: utf-8 -*-

"""
Usage:
python run.py <platform> file.hex
"""
import os
import re
import sys
import time
import chipwhisperer as cw
from setup_generic import target_set, prog_set, scope_reset


if __name__ == "__main__":

    # Connect to scope ########################################################
    scope = cw.scope()
    if not scope.connectStatus:
        scope.con()
    time.sleep(0.05)
    scope.default_setup()
    if scope.latest_fw_str > scope.fw_version_str:
        scope.upgrade_firmware()

    # Program the target ######################################################
    PLATFORM = sys.argv[1]
    SS_VER='SS_VER_1_1'
    target = target_set(scope, SS_VER)
    prog = prog_set(PLATFORM)
    cw.program_target(scope, prog, sys.argv[2])

    # Run #####################################################################
    data = ''
    # Wait for the first equal sign
    c = target.read()
    while c:
        data += c
        c = target.read()
    print(data)

    # Finish ##################################################################
    scope_reset(scope, PLATFORM)
    scope.dis()
    target.dis()
