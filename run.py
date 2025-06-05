#!/usr/bin/python

"""
Usage:
    python run.py <filename> [program]
where [program] if is some char (no matter what), would write to target;
                if it's not given, it will read from target.
"""

import sys
import re
from setup_generic import hardware_setup, scope_reset

if __name__ == '__main__':
    filename = sys.argv[1]
    program = len(sys.argv) == 3
    PLATFORM = re.match(r'.*build-(.*?)/.*\.hex', filename).group(1)
    scope, target = hardware_setup(PLATFORM, filename, program)

    target.flush()
    scope_reset(scope, PLATFORM)
    data = ''
    i = 0
    while '' not in data:
        data += target.read()
    while '' not in data:
        i+=1
        data += target.read()
    print(data)
    print("How many times to call target.read()?:", i)

    scope.dis()
    target.dis()
