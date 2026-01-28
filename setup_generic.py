#!/bin/python

"""Helper scripts generic setup."""

import chipwhisperer as cw
import time

import ctypes
from picosdk.ps5000a import ps5000a as ps
from picosdk.functions import assert_pico_ok


###############################################################################
#                                ChipWhisperer                                #
###############################################################################

def target_set(scope, SS_VER):
    """Set target according to SS version (SS_VER)."""
    try:
        if SS_VER == "SS_VER_2_1":
            target_type = cw.targets.SimpleSerial2
        elif SS_VER == "SS_VER_2_0":
            raise OSError("SS_VER_2_0 is deprecated. Use SS_VER_2_1")
        else:
            target_type = cw.targets.SimpleSerial
    except Exception:
        SS_VER = "SS_VER_1_1"
        target_type = cw.targets.SimpleSerial
    try:
        target = cw.target(scope, target_type)
    except Exception:
        print("INFO: Caught exception on reconnecting to target - attempting "
              "to reconnect to scope first.")
        print("INFO: This is a work-around when USB has died without Python "
              "knowing. Ignore errors above this line.")
        scope = cw.scope()
        target = cw.target(scope, target_type)
    print("INFO: Found ChipWhisperer 😍")
    return target


def prog_set(platform):
    """Set program according to platform."""
    if "stm" in platform or platform in ("CWLITEARM" "CWNANO"):
        return cw.programmers.STM32FProgrammer
    elif platform == "xmega" or platform in ("CW303" "CWLITEXMEGA"):
        return cw.programmers.XMEGAProgrammer
    elif "neorv32" in platform.lower():
        return cw.programmers.NEORV32Programmer
    elif platform in ("CW312_SAM4S" "CWHUSKY"):
        return cw.programmers.SAM4SProgrammer
    else:
        return None


def scope_reset(scope, platform="stm32f4"):
    """Reset target."""
    if platform in ("CW303" "CWLITEXMEGA"):
        scope.io.pdic = 'low'
        time.sleep(0.1)
        scope.io.pdic = 'high_z'  # XMEGA doesn't like pdic driven high
        time.sleep(0.1)  # xmega needs more startup time
    elif "neorv32" in platform.lower():
        raise IOError("Default iCE40 neorv32 build does not have external "
                      "reset - reprogram device to reset")
    elif platform in ("CW312_SAM4S" "CWHUSKY"):
        scope.io.nrst = 'low'
        time.sleep(0.25)
        scope.io.nrst = 'high_z'
        time.sleep(0.25)
    else:
        scope.io.nrst = 'low'
        time.sleep(0.05)
        scope.io.nrst = 'high_z'
        time.sleep(0.05)


def hardware_setup(filename, platform, ss_ver, program):
    """Set up the MCU."""
    scope = cw.scope()

    if not scope.connectStatus:
        scope.con()
    time.sleep(0.05)
    scope.default_setup()
    if scope.latest_fw_str > scope.fw_version_str:
        scope.upgrade_firmware()

    print("target:", platform)
    print("SS_VER:", ss_ver)
    scope_reset(scope, platform)
    target = target_set(scope, ss_ver)
    prog = prog_set(platform)
    if program:
        cw.program_target(scope, prog, filename)
        print("Program the target success 🎉")
    else:
        print("The target is NOT programmed; it's original setting is kept 😗")

    return scope, target


def clkgen_freq_setup(scope, target, mcu_freq):
    """Set clkgen_freq to mcu_freq and adjust target.baud accordingly."""
    clkgen_freq0 = scope.clock.clkgen_freq
    scope.clock.clkgen_freq = mcu_freq
    print(f"scope.clock.clkgen_freq changed from {clkgen_freq0} "
          f"to {scope.clock.clkgen_freq}")
    target_baud0 = target.baud
    target.baud = int(target_baud0 *
                      (scope.clock.clkgen_freq / clkgen_freq0))
    print(f"target.baud changed from {target_baud0} to {target.baud}")


def tracewhisperer_husky_setup(scope, target):
    """Set up the TraceWhisperer on Husky."""
    scope.trace.target = target
    trace = scope.trace
    trace.enabled = True
    # SWO
    trace.clock.fe_clock_src = 'target_clock'  # default: usb_clock
    assert trace.clock.fe_clock_alive, \
           "Hmm, the clock you chose doesn't seem to be active."
    trace.trace_mode = 'SWO'  # default: 'parallel'
    trace.jtag_to_swd()  # switch target into SWO mode
    # Now the complicated bit:
    acpr = 0
    trigger_freq_mul = 8
    trace.clock.swo_clock_freq = scope.clock.clkgen_freq * trigger_freq_mul
    trace.target_registers.TPI_ACPR = acpr
    trace.swo_div = trigger_freq_mul * (acpr + 1)
    assert trace.clock.swo_clock_locked, "Trigger/UART clock not locked"
    assert scope.userio.status & 0x4, "SWO line not high"
    # Disable sync frames for SWO
    trace.target_registers.DWT_CTRL = 0x40000021
    # Trigger trace capture from target FW
    trace.capture.trigger_source = 'firmware trigger'
    # What to capture
    trace.capture.raw = False
    # match on any PC match (isync) trace packet
    trace.set_pattern_match(0, [3, 8, 32])
    # enable matching rule:
    trace.capture.rules_enabled = [0]
    assert trace.capture.trigger_source == 'firmware trigger'
    assert trace.capture.mode == 'while_trig'
    # Set PC addresses to match on
    # trace.set_isync_matches(addr0=ADDR0, addr1=ADDR1, match='both')
    # Enable or disable periodic PC sampling
    trace.set_periodic_pc_sampling(enable=0)
    return trace


def input2hex(x):
    """Return hex representation of input x."""
    if isinstance(x, str):
        return bytes.hex(x.encode())
    elif isinstance(x, (int, float)):
        return f"{int(x):08x}"  # = WORDSIZ * 2. Check WORDSIZ in the *.c file.
    elif isinstance(x, bytes):
        return bytes.hex(x)
    elif isinstance(x, (list, tuple)):
        # Handle int8/uint8 array - convert to bytes then hex
        byte_values = [val & 0xff for val in x]
        return bytes(byte_values).hex()
    else:
        raise TypeError("Input must be a string, number, byte string, or int8/uint8 array.")


def cw_core_routine(cmd, text, scope, target, tracewhisperer=None,
                    addr_global=None, rel_start=None, rel_end=None,
                    match=None, verbose=False):
    """Core routine for ChipWhisperer trace capture with optional TraceWhisperer.

    Sends a command to the target, captures a power trace, and optionally
    records cycle-accurate timing information via TraceWhisperer.

    Args:
        cmd: SimpleSerial command character (e.g., 'k', 'l')
        text: Data to send (will be converted to hex via input2hex)
        scope: ChipWhisperer scope object
        target: ChipWhisperer target object
        tracewhisperer: Optional TraceWhisperer object for cycle timing
        addr_global: Global address offset in executable (required if tracewhisperer)
        rel_start: Relative start address in object file (required if tracewhisperer)
        rel_end: Relative end address in object file (required if tracewhisperer)
        match: Match mode for TraceWhisperer, e.g., 'both' (required if tracewhisperer)

    Returns:
        tuple: (wave, cycle_loc)
            - wave: numpy array of power trace samples
            - cycle_loc: List of [cycle, rule] pairs if tracewhisperer, else None

    Note:
        The ordering is critical: scope.arm() and scope.capture() MUST be called
        BEFORE tracewhisperer.read_capture_data(), even though TraceWhisperer
        doesn't directly interact with the scope's trace capture.
    """
    if tracewhisperer is not None and \
       (addr_global is None or
            rel_start is None or rel_end is None or match is None):
        raise ValueError("If 'tracewhisperer' is provided, "
                         "you should specified the rest parameters.")
    if tracewhisperer is not None:
        tracewhisperer.set_isync_matches(addr_global + rel_start,
                                         addr_global + rel_end, match=match)
        tracewhisperer.arm_trace()
    scope.arm()
    target.write(cmd + input2hex(text) + '\n')
    ret = scope.capture()
    if ret:
        print('Timeout happened during acquisition')
    # print(response)
    wave = scope.get_last_trace()
    if tracewhisperer is not None:
        raw = tracewhisperer.read_capture_data()
        cycle_loc = tracewhisperer.get_rule_match_times(raw,
                                                        rawtimes=False,
                                                        verbose=verbose)
    else:
        cycle_loc = None
    return wave, cycle_loc


###############################################################################
#                                  Pico Scope                                 #
###############################################################################

class PicoScope:
    r"""PicoScope 5000a wrapper for side-channel analysis.

    Usage:
        picoscope = PicoScope()
        picoscope.open()
        picoscope.set_chA()
        picoscope.set_chB()
        picoscope.set_timebase(preTriggerSamples=0, postTriggerSamples=5000)

        # Capture loop
        for i in range(N_trace):
            picoscope.arm()
            target.write(cmd + input2hex(text) + '\\n')
            picoscope.wait_ready()
            trace = picoscope.get_trace()
            traces.append(trace)

        picoscope.close()
    """

    def __init__(self):
        self.status = {}
        self.chandle = ctypes.c_int16()
        self.maxADC = ctypes.c_int16()
        self.chARange = None
        self.threshold_mV = 1500  # default 1500mV for 3.3V GPIO

        # Timebase parameters
        self.timebase = 0
        self.preTriggerSamples = 0
        self.postTriggerSamples = 0
        self.maxSamples = 0
        self.timeIntervalns = ctypes.c_float()

        # Capture buffers and results
        self.overflow = ctypes.c_int16()
        self.cmaxSamples = ctypes.c_int32()
        self.bufferAMax = None
        self.bufferAMin = None

        # trace
        self.time_ns = None
        self.trace_mV = None

    def open(self):
        """Open PicoScope (12-bit resolution).

        CW chipwhisperer/capture/scopes/OpenADC.py defines the default "Bits per
        ADC sample":
        > self.adc.bits_per_sample = 12
        This is the synonyms of "resolution". So in Pico we should use the same.
        """
        from picosdk.errors import PicoSDKCtypesError
        resolution = ps.PS5000A_DEVICE_RESOLUTION["PS5000A_DR_12BIT"]
        self.status["openunit"] = ps.ps5000aOpenUnit(
            ctypes.byref(self.chandle), None, resolution)

        try:
            assert_pico_ok(self.status["openunit"])
        except PicoSDKCtypesError:
            powerStatus = self.status["openunit"]
            if powerStatus in [282, 286]:
                self.status["changePowerSource"] = ps.ps5000aChangePowerSource(
                    self.chandle, powerStatus)
                assert_pico_ok(self.status["changePowerSource"])
                print(f"    Power source changed (status {powerStatus})")
            else:
                raise
        print("Device opened")

    def set_chA(self, range_str="PS5000A_1V", coupling_str="PS5000A_AC"):
        """Channel A: Power trace (data capture enabled).

        Args:
            range_str: Voltage range string, e.g. "PS5000A_500MV", "PS5000A_1V", "PS5000A_2V"
            coupling_str: "PS5000A_AC" (recommended for power trace) or "PS5000A_DC"

        Caution:
            Use PS5000A_1V or higher to avoid saturation. With PS5000A_500MV, the
            signal may clip at the range limit (constant 500mV readings).
        """
        coupling_type = ps.PS5000A_COUPLING[coupling_str]
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_A"]
        self.chARange = ps.PS5000A_RANGE[range_str]
        self.status["setChA"] = ps.ps5000aSetChannel(
            self.chandle, channel, 1, coupling_type, self.chARange, 0)
        assert_pico_ok(self.status["setChA"])
        print(f"Channel A: power trace, {coupling_str[8:]} coupling, ±{range_str[8:]}")
        # Get max ADC value. For 5000A, threshold range is typically -32767 to +32767.
        self.status["maximumValue"] = ps.ps5000aMaximumValue(
            self.chandle, ctypes.byref(self.maxADC))
        assert_pico_ok(self.status["maximumValue"])

    def set_chB(self):
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_B"]
        self.status["setChB"] = \
            ps.ps5000aSetChannel(self.chandle, channel,
                                 0,  # enabled
                                 0,  # type: AC is 0, DC is 1
                                 0,  # range
                                 0)  # analogOffset
        assert_pico_ok(self.status["setChB"])

    def set_chC(self):
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_C"]
        self.status["setChC"] = \
            ps.ps5000aSetChannel(self.chandle, channel,
                                 0,  # enabled
                                 0,  # type: AC is 0, DC is 1
                                 0,  # range
                                 0)  # analogOffset
        assert_pico_ok(self.status["setChC"])

    def set_chD(self):
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_D"]
        self.status["setChD"] = \
            ps.ps5000aSetChannel(self.chandle, channel,
                                 0,  # enabled
                                 0,  # type: AC is 0, DC is 1
                                 0,  # range
                                 0)  # analogOffset
        assert_pico_ok(self.status["setChD"])

    def set_DigitalPort(self):
        """Disable digital ports (MSO-specific)."""
        digital_port0 = ps.PS5000A_CHANNEL["PS5000A_DIGITAL_PORT0"]
        digital_port1 = ps.PS5000A_CHANNEL["PS5000A_DIGITAL_PORT1"]

        # Threshold is in ADC counts, need to convert from mV
        # representing the full input range
        # For a simple 3.3V trigger, 1500mV is about halfway
        threshold_adc = int((self.threshold_mV / 5000.0) * self.maxADC.value)

        # Enable Port 0 (D0-D7), set logic threshold
        # Parameters: handle, port, enabled, logicThresholdLevel
        self.status["SetDigitalPort"] = ps.ps5000aSetDigitalPort(
            self.chandle,
            digital_port0,
            1,      # enabled
            threshold_adc
        )
        assert_pico_ok(self.status["SetDigitalPort"])
        print(f"Digital Port 0 (D0-D7): enabled, threshold={self.threshold_mV}mV")
        ps.ps5000aSetDigitalPort(self.chandle, digital_port1, 0, 0)  # Disable Port 1 (D8-D15)

    def set_simplechannel(self, autoTrigger_ms=0):
        """Channel B: Trigger channel.

        Args:
            enable_trigger: 1 to enable trigger, 0 to disable (for standalone test)
            autoTrigger_ms: Auto-trigger timeout in ms. 0=wait forever, >0=auto-trigger
                            after timeout (useful for debugging trigger issues)
        """
        """
        # For trigger signal (GPIO), require DC coupling to see the actual voltage.
        coupling_type = ps.PS5000A_COUPLING["PS5000A_DC"]
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_B"]
        self.chBRange = ps.PS5000A_RANGE["PS5000A_5V"]  # 3.3V GPIO fits in ±5V range
        # When trigger enabled, channel must also be enabled to avoid PICO_TRIGGER_ERROR
        self.status["setChB"] = ps.ps5000aSetChannel(
            self.chandle, channel, 1, coupling_type, self.chBRange, 0)
        print(f"Channel B: rising edge trigger, DC coupling, ±5V")
        """
        from picosdk.functions import mV2adc
        channel = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_B"]
        # Channel B: the trigger channel.
        threshold_adc = int(mV2adc(self.threshold_mV, self.chBRange, self.maxADC))
        self.status["trigger"] = ps.ps5000aSetSimpleTrigger(
            self.chandle,
            1,                # enable the trigger or not
            channel,         # trigger source
            threshold_adc,    # threshold in ADC counts
            2,                # PS5000A_RISING
            0,                # no delay after trigger
            autoTrigger_ms    # 0: wait forever; >0: auto-trigger after timeout
        )
        assert_pico_ok(self.status["trigger"])
        print(f"Channel B: rising edge trigger, DC coupling, ±5V")
        print(f"Trigger: Channel B, rising edge, {self.threshold_mV}mV ({threshold_adc} ADC counts)")
        print(f"    autoTrigger: {autoTrigger_ms}ms {'(wait forever)' if autoTrigger_ms == 0 else ''}")

    def set_trigger_digital(self, autoTrigger_ms=0):
        """Set trigger on digital channel.

        Args:
            autoTrigger_ms: Auto-trigger timeout (0 = wait forever)
        """
        # Define digital direction for trigger

        digital_channel = ps.PS5000A_DIGITAL_CHANNEL["PS5000A_DIGITAL_CHANNEL_0"]
        directions = ps.PS5000A_DIGITAL_CHANNEL_DIRECTIONS(
            channel=digital_channel,
            direction=ps.PS5000A_DIGITAL_DIRECTION["PS5000A_DIGITAL_DIRECTION_RISING"]
        )

        self.status["setTriggerDigitalPortProperties"] = \
            ps.ps5000aSetTriggerDigitalPortProperties(
                self.chandle,
                ctypes.byref(directions),
                1  # nDirections
            )
        assert_pico_ok(self.status["setTriggerDigitalPortProperties"])

        # Set auto-trigger
        self.status["autoTriggerus"] = \
            ps.ps5000aSetAutoTriggerMicroSeconds(
                self.chandle,
                autoTrigger_ms * 1000  # Convert ms to µs
            )
        assert_pico_ok(self.status["autoTriggerus"])
        print(f"Digital trigger: D{digital_channel} rising edge, autoTrigger={autoTrigger_ms}ms")

    def set_timebase(self, preTriggerSamples=0, postTriggerSamples=5000):
        """Configure timebase and allocate buffers.

        Args:
            preTriggerSamples: Number of samples before trigger
            postTriggerSamples: Number of samples after trigger
        """
        self.preTriggerSamples = preTriggerSamples
        self.postTriggerSamples = postTriggerSamples
        self.maxSamples = preTriggerSamples + postTriggerSamples

        print("    Probing valid timebases...")
        timeIntervalns = ctypes.c_float()
        returnedMaxSamples = ctypes.c_int32()

        for tb in reversed(range(10)):
            re = ps.ps5000aGetTimebase2(
                self.chandle, tb, self.maxSamples,
                ctypes.byref(timeIntervalns), ctypes.byref(returnedMaxSamples), 0)
            if re == 0:  # PICO_OK
                rate_mhz = 1e9 / timeIntervalns.value / 1e6
                print(f"      timebase={tb}: {timeIntervalns.value:.1f} ns = {rate_mhz:.2f} MS/s ✓")
                self.timebase = tb
            else:
                print(f"      timebase={tb}: INVALID")
        self.status["getTimebase2"] = ps.ps5000aGetTimebase2(
            self.chandle, self.timebase, self.maxSamples,
            ctypes.byref(self.timeIntervalns), ctypes.byref(returnedMaxSamples), 0)
        assert_pico_ok(self.status["getTimebase2"])

        print(f"timeIntervalns: {self.timeIntervalns.value}")
        ti = self.timeIntervalns.value
        print(f"Set timebase {self.timebase}")
        print(f"Sample interval: {ti:.1f} ns")
        print(f"Sample rate: {1e9/ti/1e6:.2f} MS/s")
        print(f"Total samples: {self.maxSamples} "
              f"({self.preTriggerSamples} pre + {self.postTriggerSamples} post)")

    def adc_offset(self, offset):
        """Set delay between trigger and capture start (equivalent to scope.adc.offset in CW).

        Args:
            offset: Number of samples to skip AFTER trigger before recording starts.
                          This shifts the capture window later in time.

        Note:
            - scope.adc.offset (CW) = samples to skip after trigger
            - preTriggerSamples (Pico) = samples to record before trigger (different!)

        Example:
            # Skip first 1000 samples after trigger
            pico.adc_offset(1000)
        """
        self.status["setTriggerDelay"] = ps.ps5000aSetTriggerDelay(
            self.chandle, offset)
        assert_pico_ok(self.status["setTriggerDelay"])
        print(f"Trigger delay: {offset} samples")

    def arm(self):
        """Arm the scope for capture (equivalent to scope.arm() in CW)."""
        self.status["runBlock"] = ps.ps5000aRunBlock(
            self.chandle,
            self.preTriggerSamples,
            self.postTriggerSamples,
            self.timebase,
            None,  # timeIndisposedMs
            0,     # segmentIndex
            None,  # lpReady callback
            None   # pParameter
        )
        assert_pico_ok(self.status["runBlock"])

    def wait_ready(self):
        """Wait for capture to complete (equivalent to scope.capture() in CW)."""
        ready = ctypes.c_int16(0)
        check = ctypes.c_int16(0)
        while ready.value == check.value:
            self.status["isReady"] = ps.ps5000aIsReady(
                self.chandle, ctypes.byref(ready))

    def set_buffer(self):
        """Allocate buffers for captured data (the trace)."""
        self.bufferAMax = (ctypes.c_int16 * self.maxSamples)()
        self.bufferAMin = (ctypes.c_int16 * self.maxSamples)()

        source = ps.PS5000A_CHANNEL["PS5000A_CHANNEL_A"]
        self.status["setDataBuffersA"] = ps.ps5000aSetDataBuffers(
            self.chandle, source,
            ctypes.byref(self.bufferAMax),
            ctypes.byref(self.bufferAMin),
            self.maxSamples,
            0, 0)
        assert_pico_ok(self.status["setDataBuffersA"])

    def get_trace(self):
        """Get the captured trace as numpy array in mV.

        Returns:
            numpy array of voltage values in mV
        """
        from picosdk.functions import adc2mV
        import numpy as np

        self.cmaxSamples = ctypes.c_int32(self.maxSamples)
        self.status["getValues"] = ps.ps5000aGetValues(
            self.chandle,
            0,
            ctypes.byref(self.cmaxSamples),
            0, 0, 0,
            ctypes.byref(self.overflow)
        )
        assert_pico_ok(self.status["getValues"])

        trace_mV = adc2mV(self.bufferAMax, self.chARange, self.maxADC)
        self.trace_mV = np.array(trace_mV)
        self.time_ns = \
            np.linspace(0,
                        (self.cmaxSamples.value - 1) * self.timeIntervalns.value,
                        self.cmaxSamples.value)

    def close(self):
        """Close the PicoScope (equivalent to scope.dis() in CW)."""
        self.status["stop"] = ps.ps5000aStop(self.chandle)
        assert_pico_ok(self.status["stop"])

        self.status["close"] = ps.ps5000aCloseUnit(self.chandle)
        assert_pico_ok(self.status["close"])
        print("Device closed")

    def debug(self):
        """Print debug information about the captured trace."""
        import numpy as np

        timeIntervalns = self.timeIntervalns
        rate_mhz = 1e9 / timeIntervalns.value / 1e6
        trace = self.trace_mV

        print("\n[Debug Info]")
        print(f"    timebase: {self.timebase}, {timeIntervalns.value:.1f} ns = {rate_mhz:.2f} MS/s")
        print(f"    Trigger threshold: {self.threshold_mV}mV")
        print(f"    Overflow flag: {self.overflow.value} (0 = OK, non-zero = clipping)")
        print(f"    Max ADC value: {self.maxADC.value}")
        print(f"    Samples retrieved: {self.cmaxSamples.value}")
        print(f"    Raw ADC (first 5): {list(self.bufferAMax[:5])}")
        print(f"    Raw ADC (last 5):  {list(self.bufferAMax[-5:])}")
        print(f"    mV (first 5): {trace[:5]}")
        print(f"    mV (last 5):  {trace[-5:]}")
        print(f"    mV min: {trace.min():.2f}")
        print(f"    mV max: {trace.max():.2f}")
        print(f"    mV mean: {trace.mean():.2f}")
        print(f"    mV std: {trace.std():.2f}")

        # Check for suspicious constant values
        # Voltage range lookup (mV full scale for each PS5000A_RANGE index)
        RANGE_MV = [10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]
        range_max_mV = RANGE_MV[self.chARange]  # Get actual range in mV
        saturation_threshold = range_max_mV * 0.99  # 99% of full scale

        unique_values = len(np.unique(trace))
        print(f"    Unique values: {unique_values}")
        print(f"    Range: ±{range_max_mV} mV, saturation threshold: ±{saturation_threshold:.0f} mV")

        if unique_values < 10:
            print("    WARNING: Very few unique values - signal may be constant or saturated!")
        if trace.std() < 1.0:
            print("    WARNING: Very low standard deviation - signal may be constant!")
        if abs(trace.max()) >= saturation_threshold or abs(trace.min()) >= saturation_threshold:
            print("    WARNING: Signal near range limit - may be saturating!")

###############################################################################
#                       AES Model & Hamming Weight Setup                      #
###############################################################################

SBOX = [
    # 0    1    2    3    4    5    6    7    8    9    a    b    c    d    e    f
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,  # 0
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,  # 1
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,  # 2
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,  # 3
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,  # 4
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,  # 5
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,  # 6
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,  # 7
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,  # 8
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,  # 9
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,  # a
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,  # b
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,  # c
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,  # d
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,  # e
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16   # f
]


def aes_internal(indata, key):
    """SBOX[indata ^ key]."""
    return SBOX[indata ^ key]


def hw8(a):
    """Hamming weight of 8-bit integer a."""
    a = (a & 0x55) + ((a >> 1) & 0x55)
    a = (a & 0x33) + ((a >> 2) & 0x33)
    a = (a & 0x0F) + ((a >> 4) & 0x0F)
    return a


HW = [hw8(n) for n in range(256)]


###############################################################################
#                                Plotting Setup                               #
###############################################################################

"""
plt.rc('font', size=8)
plt.rc('xtick', labelsize=8)
plt.rc('ytick', labelsize=8)
plt.rc('figure', titlesize=12)
"""
