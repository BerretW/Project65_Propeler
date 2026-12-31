"""Instruction-level logical test for the actual host_bus.pio source.

No pad/translator propagation, metastability, or GPIO synchronizer model.
This is not a hardware timing test.
"""
from collections import deque
from pathlib import Path
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "Firmware" / "host_bus.pio"
MASK = 0xFFFFFFFF
CS = 1 << 12
RD = 1 << 11
A0 = 1 << 8


class Bus:
    def __init__(self):
        self.code, self.labels = [], {}
        for line in SOURCE.read_text().splitlines():
            line = line.partition(";")[0].strip()
            if not line or line.startswith("."):
                continue
            if line.endswith(":"):
                self.labels[line[:-1]] = len(self.code)
            else:
                self.code.append(line.replace(",", " ").split())
        assert len(self.code) <= 32
        self.r = dict(x=0, y=0, osr=0, isr=0, pins=0, pindirs=0)
        self.pc = 0
        self.tx = deque([0xff10])
        self.rx = deque()
        self.inputs = CS | RD

    def step(self):
        op, *arg = self.code[self.pc]
        r = self.r
        pc = (self.pc + 1) % len(self.code)
        if op == "pull":
            assert arg == ["noblock"]
            r["osr"] = self.tx.popleft() if self.tx else r["x"]
        elif op == "push":
            assert arg == ["noblock"] and len(self.rx) < 4
            self.rx.append(r["isr"])
        elif op == "mov":
            dst, src = arg
            if src == "pins":
                value = ((self.inputs >> 8) | (self.inputs << 24)) & MASK
            elif src == "null":
                value = 0
            elif src == "~null":
                value = MASK
            else:
                value = r[src]
            r[dst] = value
        elif op == "out":
            dst, count = arg[0], int(arg[1])
            value = r["osr"] & ((1 << count) - 1)
            r["osr"] >>= count
            if dst != "null":
                r[dst] = value
        elif op == "set":
            r[arg[0]] = int(arg[1])
        elif op == "jmp":
            if len(arg) == 1 or arg[0] == "pin" and self.inputs & CS or arg[0] == "!y" and not r["y"]:
                pc = self.labels[arg[-1]]
        elif op == "wait":
            assert arg == ["1", "gpio", "12"]
            if not self.inputs & CS:
                pc = self.pc
        else:
            raise AssertionError(op)
        self.pc = pc
        assert r["pindirs"] in (0, 0xff)

    def advance(self, ticks):
        for _ in range(ticks):
            self.step()

    def idle(self, ticks=24):
        self.inputs = RD | CS
        self.advance(ticks)
        assert not self.r["pindirs"]

    def read(self, address, ticks=32):
        self.inputs = A0 if address else 0
        self.advance(ticks)
        assert self.r["pindirs"] == 0xff
        result = self.r["pins"]
        self.idle()
        return result

    def write(self, address, data):
        # Exercise late-arriving write data.
        self.inputs = RD | (A0 if address else 0)
        self.advance(10)
        self.inputs |= data
        for _ in range(24):
            self.step()
            assert not self.r["pindirs"]
        self.idle()
        assert len(self.rx) == 1
        event = self.rx.popleft()
        assert event & 1 == address and event >> 24 == data


class TestBus(unittest.TestCase):
    def test_registers_and_busy(self):
        for phase in range(6):
            with self.subTest(phase=phase):
                b = Bus()
                b.idle(24 + phase)
                self.assertEqual(b.read(0), 0x10)
                self.assertEqual(b.read(1), 0xff)
                b.write(0, 2)
                # CPU completion deliberately delayed: BUSY is already set.
                self.assertEqual(b.read(0), 0x12)
                self.assertEqual(b.read(0), 0x12)
                b.tx.append(0x0210)
                b.idle()
                self.assertEqual(b.read(0), 0x10)
                self.assertEqual(b.read(1), 2)
                b.write(1, 0x9f)
                self.assertEqual(b.read(0), 0x12)
                b.tx.append(0xef11)
                b.idle()
                self.assertEqual(b.read(0), 0x11)
                self.assertEqual(b.read(1), 0xef)

    def test_all_write_bytes(self):
        b = Bus()
        b.idle()
        for addr in range(2):
            for value in range(256):
                b.write(addr, value)
                b.tx.append(0xff10)
                b.idle(24 + value % 3)


if __name__ == "__main__":
    unittest.main()
