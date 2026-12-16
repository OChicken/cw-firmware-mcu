#!/usr/bin/env python3
"""SimpleSerial host client, independent of ChipWhisperer.

Based on Julius's scakit/simpleserial.py (mmldsa_attack): the protocol client
takes any byte transport with write / read_until / flush / reset_input_buffer
(e.g. a serial.Serial); the scope is not involved. One class per firmware
version, same API:

    from simpleserial import SimpleSerial_1p2, HuskyCDC
    target = SimpleSerial_1p2(HuskyCDC(baudrate=SimpleSerial_1p2.BAUD))
    target.send('E', b'hello')
    target.recv()          # → [('r', b'hello'), ('e', b'\\x00')]

    SimpleSerialBase       transport, deadlines, recv / query, built-ins,
     ├─ SimpleSerial_1p0   ASCII-hex lines, printf replies
     └─ SimpleSerial_1p2   COBS frames with CRC

After a request the target sends any number of replies, then always an ack
with the callback's return code. recv() returns them as frames:

            request                     reply                  ack
    SS 1.0  cmd hex(data) \\n           one text line → 'r'    zXX\\n  → 'e'
    SS 1.2  COBS(cmd|lenL|lenH|data|crc) 00, same layout both ways, 'r' / 'e'

send(cmd, data) takes data as anything to_bytes() accepts: bytes, str, an int
(4 bytes, big-endian, two's complement) or a list of int8 / uint8.
"""

from cobs import cobs
import enum
from typing import Optional, Tuple, List
import time

import serial
from serial.tools import list_ports
from setup_generic import ring_yaha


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

MAX_SS_LEN = 4096               # simpleserial/simpleserial.c, SS 1.0 and 1.2
WORDSIZ = 4                     # bytes of an int in to_bytes(); see the firmware's get_int()


def to_bytes(x) -> bytes:
    """Request data → bytes, for send(). Formerly setup_generic.input2hex
    without the hex step (input2hex(x) == to_bytes(x).hex()).

    bytes / bytearray   as is
    str                 its UTF-8 encoding
    int, float          int(x) as WORDSIZ bytes, big-endian, two's complement
    list / tuple        int8 or uint8 values, one byte each (x & 0xff)
    numpy array         as its tolist(): one byte per value, any dtype
    """
    if isinstance(x, (bytes, bytearray, memoryview)):
        return bytes(x)
    if isinstance(x, str):
        return x.encode()
    if isinstance(x, (int, float)):
        return (int(x) & (2**(8*WORDSIZ) - 1)).to_bytes(WORDSIZ, "big")
    if isinstance(x, (list, tuple)):
        # Handle int8/uint8 array - convert to bytes
        return bytes(int(v) & 0xff for v in x)
    if hasattr(x, "tolist"):                # numpy array / scalar: as its list / int
        return to_bytes(x.tolist())
    raise TypeError(f"cannot send {type(x).__name__}: use bytes, str, int, "
                    "or a list of int8 / uint8")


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
    - Any port reconfiguration (pyserial applies even a `timeout` change with
      tcsetattr) makes the Husky re-apply its line coding and drop the bytes
      in flight. So the port keeps a short fixed read `timeout`, and
      SimpleSerial enforces its own deadlines on top. Changing `baudrate`
      (e.g. clkgen_freq_setup) is fine: it is meant to reconfigure.
    """
    VID = 0x2b3e

    def __init__(self, sn: Optional[str] = None, baudrate: int = 230400,
                 timeout: float = 0.05, chunk: int = 256):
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

class SimpleSerialBase():
    """Version-independent part. Subclasses set VERSION, BAUD, FRAMEBYTE and
    implement _send (one request on the wire) and recv_frame (one reply
    frame back)."""
    VERSION:SimpleSerialVersion
    BAUD:int                        # at 7.37 MHz, hal/stm32f4/stm32f4_hal.c
    FRAMEBYTE:bytes                 # end of one frame on the wire

    def __init__(self, serial):
        if not (hasattr(serial, "read_until") and hasattr(serial, "write")):
            raise ValueError("transport needs write() and read_until()")
        self.serial = serial
        self.timeout = 2.0       # s, per frame; never set on the transport
        self._rx = bytearray()   # bytes received but not yet returned

    def __enter__(self):
        self.serial.__enter__()
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        self.serial.__exit__(exc_type, exc_value, traceback)

    @property
    def ss_ver(self) -> SimpleSerialVersion:
        return self.VERSION

    # --- requests and replies ------------------------------------------------

    def send(self, cmd, data=b'') -> None:
        """Send one request. cmd: a char or its code; data: see to_bytes()."""
        if isinstance(cmd, str):
            cmd = ord(cmd)
        data = to_bytes(data)
        if len(data) > MAX_SS_LEN:
            raise ValueError(f"SimpleSerial carries at most {MAX_SS_LEN} bytes, got {len(data)}")
        self._send(cmd, data)

    def _send(self, cmd:int, data:bytes) -> None:
        raise NotImplementedError

    def recv_frame(self, timeout:Optional[float]=None) -> Tuple[int, bytes]:
        """Receive one frame → (cmd code, data). timeout in s (default self.timeout)."""
        raise NotImplementedError

    def recv(self, timeout:Optional[float]=None) -> List[Tuple[str, bytes]]:
        """Receive the reply frames of one request, up to and including the
        'e' ack → [(cmd, data), …]. timeout: per frame, in s (default
        self.timeout); give more for slow commands."""
        frames = []
        while True:
            cmd, data = self.recv_frame(timeout)
            frames.append((chr(cmd), data))
            if cmd == SS_ERR:
                return frames

    def query(self, cmd, data=b'', check:bool=True,
              timeout:Optional[float]=None) -> List[bytes]:
        """send + recv → the data of the 'r' frames (SS 1.0: the text lines).
        check: raise ResponseException unless the ack is SS_ERR_OK."""
        self.send(cmd, data)
        frames = self.recv(timeout)
        err = frames[-1][1]
        if check and err != SS_ERR_OK:
            raise ResponseException(SS_ERR, err)
        return [d for c, d in frames[:-1] if c == 'r']

    def check_response(self,
                       exp_rsp:int = SS_ERR,
                       exp_data:Optional[bytes] = SS_ERR_OK) -> Tuple[int, bytes]:
        rsp, data = self.recv_frame()
        if rsp != exp_rsp or (exp_data is not None and data != exp_data):
            raise ResponseException(rsp, data)
        return rsp, data

    def _read_frame(self, timeout:Optional[float]=None) -> bytes:
        """Bytes up to and including the next FRAMEBYTE, within `timeout` s
        (default self.timeout). On a timeout the partial frame stays in
        self._rx for the next call."""
        deadline = time.monotonic() + (self.timeout if timeout is None else timeout)
        while True:
            k = self._rx.find(self.FRAMEBYTE)
            if k >= 0:
                out = bytes(self._rx[:k + 1])
                del self._rx[:k + 1]
                return out
            if time.monotonic() > deadline:
                raise TimeoutError(f"no frame end, got {bytes(self._rx[:40])!r}")
            self._rx += self.serial.read_until(self.FRAMEBYTE)

    def reset_communication(self):
        """End any half-sent request: frame ends make the firmware drop it."""
        self.serial.write(self.FRAMEBYTE * 5)
        self.serial.flush()
        time.sleep(0.1)
        self.reset_input_buffer()

    # --- built-in commands ---------------------------------------------------

    def _parse_version(self, r:bytes) -> SimpleSerialVersion:
        raise NotImplementedError

    @property
    def version(self) -> SimpleSerialVersion:
        (r,) = self.query("v")
        return self._parse_version(r)

    @property
    def supported_commands(self) -> List[int]:
        (r,) = self.query("w")
        return list(r)

    @property
    def board_name(self) -> str:
        (r,) = self.query("y")
        return r.decode("ascii")

    @property
    def executable_name(self) -> str:
        (r,) = self.query("x")
        return r.decode("ascii")

    ###########################################################################
    #   cw.targets.SimpleSerial look-alike, for TraceWhisperer and the scope  #
    #   helpers in setup_generic.py (scope.trace.target = target)            #
    ###########################################################################

    def _render(self, data:bytes) -> str:
        """One 'r' frame as a text line, for read()."""
        raise NotImplementedError

    def simpleserial_write(self, cmd, data=b'', end=None):
        """TraceWhisperer sends 's' / 'c' and never reads their ack: drop
        whatever is left before the next request."""
        self.reset_input_buffer()
        self.send(cmd, bytes(data))

    def read(self, num_char:int=0, timeout:int=250) -> str:
        """The reply as SS 1.x text, like cw.targets.SimpleSerial.read():
        one line per reply (see _render), then 'zXX' from the ack.
        TraceWhisperer's getreg parses int(line[1:], 16) of the first line.
        timeout in ms, per frame (TraceWhisperer default 250). On a timeout,
        returns what came so far (possibly ''), so loops like
        `while 'z00' not in buf: buf += read()` keep working for slow commands."""
        lines = []
        try:
            while True:
                cmd, d = self.recv_frame(timeout / 1000 if timeout else None)
                if cmd == SS_ERR:
                    lines.append("z%02x" % d[0])
                    break
                lines.append(self._render(d))
        except TimeoutError:
            pass
        return "".join(l + "\n" for l in lines)

    def write(self, data):
        """Raw write (str or bytes), for code written against
        cw.targets.SimpleSerial, e.g. target.write(cmd + hex + '\\n') on SS 1.0.
        New code: send()."""
        if isinstance(data, str):
            data = data.encode("latin-1")
        self.serial.write(bytes(data))

    def reset_input_buffer(self):
        self._rx.clear()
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
        ring_yaha()
        self.serial.close()

    def close(self):
        self.serial.close()


class SimpleSerial_1p0(SimpleSerialBase):
    """SS 1.0: request = cmd + hex(data) + '\n'; replies are the callback's
    printf lines, then 'zXX\n'.

    An unknown cmd or a non-hex digit gets no reply at all (the firmware
    returns silently), so recv() times out. A reply line that is exactly
    'z' + 2 hex digits would be taken for the ack: don't print such lines."""
    VERSION = SimpleSerialVersion.SS_VER_1_0
    BAUD = 38400
    FRAMEBYTE = b'\n'

    def _send(self, cmd:int, data:bytes) -> None:
        self.serial.write(bytes([cmd]) + data.hex().encode() + self.FRAMEBYTE)

    def recv_frame(self, timeout:Optional[float]=None) -> Tuple[int, bytes]:
        """One printf line → (SS_RSP, line), or the ack 'zXX' → (SS_ERR, bytes([XX]))."""
        line = self._read_frame(timeout).rstrip(b'\r\n')
        if len(line) == 3 and line[:1] == b'z':
            try:
                return SS_ERR, bytes([int(line[1:], 16)])
            except ValueError:
                pass
        return SS_RSP, line

    def _parse_version(self, r:bytes) -> SimpleSerialVersion:
        major, minor = r.decode().split(".")  # text "1.0"
        return SimpleSerialVersion(int(major) << 4 | int(minor))

    def _render(self, data:bytes) -> str:
        return data.decode("latin-1")         # the printed line, as is


class SimpleSerial_1p2(SimpleSerialBase):
    """SS 1.2: COBS(cmd | lenL | lenH | data | crc) 00 in both directions,
    crc = CRC-8 (poly 0x4D) over cmd … data. Errors come back as the 'e'
    code: 0x01 cmd, 0x02 CRC, 0x04 length / malformed COBS."""
    VERSION = SimpleSerialVersion.SS_VER_1_2
    BAUD = 230400
    FRAMEBYTE = b'\x00'

    def _send(self, cmd:int, data:bytes) -> None:
        cmdstr = bytearray([cmd, len(data) & 0xFF, len(data) >> 8]) + data
        cmdstr.append(ss_crc(cmdstr))
        self.serial.write(cobs.encode(cmdstr) + self.FRAMEBYTE)

    def recv_frame(self, timeout:Optional[float]=None) -> Tuple[int, bytes]:
        data = b''
        while len(data) < 2:              # skip empty frames (stray 00 bytes)
            data = self._read_frame(timeout).strip(self.FRAMEBYTE)
        data = cobs.decode(data)
        if len(data) < 4:                 # cmd, lenL, lenH, crc
            raise SimpleSerialException("Response header too small")
        cmd = data[0]
        size = (data[2] << 8) | data[1]
        expcrc = ss_crc(data[:-1])
        data, crc = data[3:-1], data[-1]
        if len(data) != size:
            raise SimpleSerialException("Response data field too small")
        if crc != expcrc:
            raise SimpleSerialException("CRC missmatch")
        return cmd, data

    def _parse_version(self, r:bytes) -> SimpleSerialVersion:
        return SimpleSerialVersion(r[0])

    def _render(self, data:bytes) -> str:
        return "r" + data.hex()               # binary → 'r' + hex
