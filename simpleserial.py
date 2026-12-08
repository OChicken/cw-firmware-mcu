#!/usr/bin/env python3

from cobs import cobs
import enum
from typing import Optional, Tuple, List
import time


def cwcrc(data: bytes, poly: int = 0x4D) -> int:
    crc = 0
    for d in data:
        crc ^= d
        for b in range(8):
            crc = ((crc << 1) ^ poly) if (crc & 0x80) else (crc << 1)
        crc &= 0xff
    return crc


class SimpleSerialVersion(enum.IntEnum):
    SS_VER_1_0 = 0
    SS_VER_1_1 = 1
    SS_VER_2_0 = 2
    SS_VER_2_1 = 3
    SS_VER_2_1l = 255


SS_ERR = ord("e")
SS_RSP = ord("r")
SS_ERR_OK = bytes([0])
SS_ERR_CMD = bytes([1])
SS_ERR_CRC = bytes([2])
SS_ERR_TIMEOUT = bytes([3])
SS_ERR_LEN = bytes([4])
SS_ERR_FRAME_BYTE = bytes([5])


class SimpleSerialException(Exception):
    pass


class ResponseException(Exception):
    def __init__(self, rsp, data):
        super(ResponseException, self).__init__(f"Received unexpected response: {rsp} {data.hex()}")
        self.rsp = rsp
        self.data = data


class SimpleSerial():

    def __init__(self, serial,
                 ss_ver:SimpleSerialVersion=SimpleSerialVersion.SS_VER_2_1l):
        if ss_ver not in [SimpleSerialVersion.SS_VER_2_1, SimpleSerialVersion.SS_VER_2_1l]:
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

    def send(self, cmd:int, scmd:int, data:bytes) -> None:
        if self.ss_ver == SimpleSerialVersion.SS_VER_2_1l:
            if len(data) > 2**16:
                raise ValueError
            lenl = len(data) & 0xFF
            lenh = (len(data) >> 8) & 0xFF
            cmdstr = bytearray([cmd, scmd, lenl, lenh]) + data
        elif self.ss_ver == SimpleSerialVersion.SS_VER_2_1:
            if len(data) > 2**8:
                raise ValueError
            cmdstr = bytearray([cmd, scmd, len(data)]) + data
        else:
            raise NotImplementedError
        cmdstr.append(cwcrc(cmdstr))
        self.serial.write(cobs.encode(cmdstr))
        self.serial.write(bytes(1))

    def recv(self) -> Tuple[int, bytes]:
        data = b''
        while len(data) < 2:
            data += self.serial.read_until(self.framebyte).strip(self.framebyte)
        data = cobs.decode(data)
        expcrc = cwcrc(data[:-1])
        cmd = data[0]
        if self.ss_ver == SimpleSerialVersion.SS_VER_2_1l:
            if len(data) < 3:
                raise SimpleSerialException("Response header too small")
            size = (data[2] << 8) | data[1]
            data, crc = data[3:-1], data[-1]
        elif self.ss_ver == SimpleSerialVersion.SS_VER_2_1:
            if len(data) < 2:
                raise SimpleSerialException("Response header too small")
            size = data[1]
            data, crc = data[2:], data[-1]
        else:
            raise NotImplementedError
        if len(data) != size:
            raise SimpleSerialException("Response data field too small")
        if crc != expcrc:
            raise SimpleSerialException("CRC missmatch")
        return cmd, data

    def check_response(self, exp_rsp:int=SS_ERR, exp_data:Optional[bytes]=SS_ERR_OK) -> Tuple[int, bytes]:
        rsp, data = self.recv()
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
        self.send(ord("v"), 0, bytes())
        _, version = self.check_response(SS_RSP, None)
        self.check_response()
        return SimpleSerialVersion(version[0])

    @property
    def supported_commands(self) -> List[int]:
        self.send(ord("w"), 0, bytes())
        _, commands = self.check_response(SS_RSP, None)
        self.check_response()
        return list(commands)

    @property
    def board_name(self) -> str:
        self.send(ord("y"), 0, bytes())
        _, board = self.check_response(SS_RSP, None)
        self.check_response()
        return board.decode("ascii")

    @property
    def executable_name(self) -> str:
        self.send(ord("x"), 0, bytes())
        _, board = self.check_response(SS_RSP, None)
        self.check_response()
        return board.decode("ascii")
