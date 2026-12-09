#!/usr/bin/env python3
"""SimpleSerial host client, independent of ChipWhisperer.

Based on Julius's scakit/simpleserial.py (mmldsa_attack): the protocol client
takes any byte transport with write / read_until / flush / reset_input_buffer
(e.g. a serial.Serial); the scope is not involved. Supports SS 1.2 (this
repo's firmware) and SS 2.1 / 2.1l (Julius's firmware).

    from simpleserial import SimpleSerial, SimpleSerialVersion, HuskyCDC
    target = SimpleSerial(HuskyCDC(), SimpleSerialVersion.SS_VER_1_2)
    target.send('E', b'hello')
    target.recv()          # → [('r', b'hello'), ('e', b'\\x00')]

SS 1.2 frame, both directions:  COBS(cmd | lenL | lenH | data | crc) 00
After a request the target sends any number of reply frames, then always an
'e' frame carrying the callback's return code.
"""

from cobs import cobs
import enum
from typing import Optional, Tuple, List
import time

import serial
from serial.tools import list_ports


def ss_crc(data: bytes, poly: int = 0x4D) -> int:
    crc = 0
    for d in data:
        crc ^= d
        for b in range(8):
            crc = ((crc << 1) ^ poly) if (crc & 0x80) else (crc << 1)
        crc &= 0xff
    return crc


class SimpleSerialVersion(enum.IntEnum):
    """The byte the firmware's 'v' command returns."""
    SS_VER_1_0 = 0x10
    SS_VER_1_2 = 0x12  # Essentially Julius's 2.1l framing without scmd


SS_ERR = ord("e")
SS_RSP = ord("r")
SS_ERR_OK = bytes([0])
SS_ERR_CMD = bytes([1])
SS_ERR_CRC = bytes([2])
SS_ERR_TIMEOUT = bytes([3])
SS_ERR_LEN = bytes([4])
SS_ERR_FRAME_BYTE = bytes([5])

MAX_SS_LEN = 4096               # simpleserial/simpleserial.c, SS 1.2


class SimpleSerialException(Exception):
    pass


class ResponseException(Exception):
    def __init__(self, rsp, data):
        super(ResponseException, self).__init__(f"Received unexpected response: {rsp} {data.hex()}")
        self.rsp = rsp
        self.data = data


###############################################################################
#                                  Transport                                  #
###############################################################################

class HuskyCDC(serial.Serial):
    """The UART of a ChipWhisperer Husky / Husky Plus through its USB-CDC tty.

    Board services stay with the scope: it must route the UART to the CDC
    port first (scope.io.cdc_enabled = 1, see setup_generic.hardware_setup),
    and back to 0 before programming the target.

    Two Husky quirks, found on hardware:
    - The line coding (baud) is applied only when it *changes*: opening the
      port at the baud the driver already had leaves the USART at whatever
      the vendor path set (default_setup: 38400). So open, then force a change.
    - A write of more than ~2 KB in one go loses bytes on the way to the
      target. Writes are paced at line rate, in chunks of `chunk` bytes; this
      costs nothing, the UART is the bottleneck anyway.
    """
    VID = 0x2b3e

    def __init__(self, sn: Optional[str] = None, baudrate: int = 230400,
                 timeout: float = 2.0, chunk: int = 256):
        super().__init__(self.find_port(sn), baudrate, timeout=timeout)
        self.chunk = chunk
        self.force_line_coding()

    @classmethod
    def find_port(cls, sn: Optional[str] = None) -> str:
        ports = [p for p in list_ports.comports()
                 if p.vid == cls.VID and (sn is None or p.serial_number == sn)]
        if len(ports) != 1:
            raise SimpleSerialException(
                f"expected 1 Husky CDC port (sn={sn}), found {[p.device for p in ports]}")
        return ports[0].device

    def force_line_coding(self):
        baud = self.baudrate
        self.baudrate = 9600 if baud != 9600 else 115200
        self.baudrate = baud

    def write(self, data) -> int:
        data = bytes(data)
        gap = self.chunk * 10 / self.baudrate   # 8N1: 10 bits per byte
        for i in range(0, len(data), self.chunk):
            super().write(data[i:i + self.chunk])
            if len(data) > self.chunk:
                self.flush()
                time.sleep(gap)
        return len(data)


###############################################################################
#                                   Protocol                                  #
###############################################################################

class SimpleSerial():

    def __init__(self, serial,
                 ss_ver:SimpleSerialVersion=SimpleSerialVersion.SS_VER_1_2):
        if ss_ver not in [SimpleSerialVersion.SS_VER_1_0,
                          SimpleSerialVersion.SS_VER_1_2]:
            raise NotImplementedError
        if not (hasattr(serial, "read_until") and hasattr(serial, "write")):
            raise ValueError
        self.serial = serial
        self.ss_ver = ss_ver
        self.framebyte = bytes([0])

    def __enter__(self):
        self.serial.__enter__()
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        self.serial.__exit__(exc_type, exc_value, traceback)

    def send(self, cmd, data:bytes=b'') -> None:
        """Send one request. cmd: a char or its code."""
        if isinstance(cmd, str):
            cmd = ord(cmd)
        data = bytes(data)
        if self.ss_ver == SimpleSerialVersion.SS_VER_1_0:
            raise NotImplementedError
        elif self.ss_ver == SimpleSerialVersion.SS_VER_1_2:
            if len(data) > MAX_SS_LEN:
                raise ValueError(f"SS 1.2 carries at most {MAX_SS_LEN} bytes, got {len(data)}")
            cmdstr = bytearray([cmd, len(data) & 0xFF, len(data) >> 8]) + data
        else:
            raise NotImplementedError
        cmdstr.append(ss_crc(cmdstr))
        self.serial.write(cobs.encode(cmdstr) + self.framebyte)

    def recv_frame(self) -> Tuple[int, bytes]:
        """Receive one frame → (cmd code, data)."""
        data = b''
        while len(data) < 2:
            raw = self.serial.read_until(self.framebyte)
            if not raw.endswith(self.framebyte):        # read_until timed out
                raise TimeoutError(f"no frame end, got {bytes(raw[:40])!r}")
            data += raw.strip(self.framebyte)
        data = cobs.decode(data)
        expcrc = ss_crc(data[:-1])
        cmd = data[0]
        if self.ss_ver == SimpleSerialVersion.SS_VER_1_2:
            if len(data) < 4:
                raise SimpleSerialException("Response header too small")
            size = (data[2] << 8) | data[1]
            data, crc = data[3:-1], data[-1]
        else:
            raise NotImplementedError
        if len(data) != size:
            raise SimpleSerialException("Response data field too small")
        if crc != expcrc:
            raise SimpleSerialException("CRC missmatch")
        return cmd, data

    def recv(self, timeout:Optional[float]=None) -> List[Tuple[str, bytes]]:
        """Receive the reply frames of one request, up to and including the
        'e' ack → [(cmd, data), …]. timeout: per frame, in s (default: the
        transport's)."""
        old = getattr(self.serial, "timeout", None)
        if timeout is not None:
            self.serial.timeout = timeout
        try:
            frames = []
            while True:
                cmd, data = self.recv_frame()
                frames.append((chr(cmd), data))
                if cmd == SS_ERR:
                    return frames
        finally:
            if timeout is not None:
                self.serial.timeout = old

    def query(self, cmd, data:bytes=b'', scmd:int=0, check:bool=True,
              timeout:Optional[float]=None) -> List[bytes]:
        """send + recv → the data of the 'r' frames. check: raise
        ResponseException unless the ack is SS_ERR_OK."""
        self.send(cmd, data, scmd)
        frames = self.recv(timeout)
        err = frames[-1][1]
        if check and err != SS_ERR_OK:
            raise ResponseException(SS_ERR, err)
        return [d for c, d in frames[:-1] if c == 'r']

    def check_response(self, exp_rsp:int=SS_ERR, exp_data:Optional[bytes]=SS_ERR_OK) -> Tuple[int, bytes]:
        rsp, data = self.recv_frame()
        if rsp != exp_rsp or (exp_data is not None and data != exp_data):
            raise ResponseException(rsp, data)
        return rsp, data

    def reset_communication(self):
        self.serial.write(bytes(5))
        self.serial.flush()
        time.sleep(0.1)
        self.serial.reset_input_buffer()

    @property
    def version(self) -> SimpleSerialVersion:
        self.send("v")
        _, version = self.check_response(SS_RSP, None)
        self.check_response()
        return SimpleSerialVersion(version[0])

    @property
    def supported_commands(self) -> List[int]:
        self.send("w")
        _, commands = self.check_response(SS_RSP, None)
        self.check_response()
        return list(commands)

    @property
    def board_name(self) -> str:
        self.send("y")
        _, board = self.check_response(SS_RSP, None)
        self.check_response()
        return board.decode("ascii")

    @property
    def executable_name(self) -> str:
        self.send("x")
        _, board = self.check_response(SS_RSP, None)
        self.check_response()
        return board.decode("ascii")

    ###########################################################################
    #   cw.targets.SimpleSerial look-alike, for TraceWhisperer and the scope  #
    #   helpers in setup_generic.py (scope.trace.target = target)            #
    ###########################################################################

    def simpleserial_write(self, cmd, data=b'', end=None):
        """TraceWhisperer sends 's' / 'c' and never reads their ack: drop
        whatever is left before the next request."""
        self.reset_input_buffer()
        self.send(cmd, bytes(data))

    def read(self, num_char:int=0, timeout:int=250) -> str:
        """One reply as text: a line 'r<hex>' per 'r' frame, then 'zXX' from
        the ack. TraceWhisperer's getreg parses int(line[1:], 16) of the
        first line. timeout in ms, per frame (TraceWhisperer default 250)."""
        frames = self.recv(timeout / 1000 if timeout else None)
        lines = ["r" + d.hex() for c, d in frames[:-1] if c == 'r']
        lines.append("z%02x" % frames[-1][1][0])
        return "\n".join(lines) + "\n"

    def reset_input_buffer(self):
        self.serial.reset_input_buffer()

    def flush(self):
        self.reset_input_buffer()

    @property
    def baud(self) -> int:
        return self.serial.baudrate

    @baud.setter
    def baud(self, baud:int):
        self.serial.baudrate = int(baud)

    def is_done(self) -> bool:
        return True

    def dis(self):
        self.serial.close()

    def close(self):
        self.serial.close()
