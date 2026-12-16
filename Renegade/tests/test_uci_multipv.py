#!/usr/bin/env python3
"""Run with: python3 tests/test_uci_multipv.py path/to/renegade"""
import queue
import re
import subprocess
import sys
import threading
import unittest

ENGINE = sys.argv.pop(1)


class UCI(unittest.TestCase):
    def setUp(self):
        self.proc = subprocess.Popen([ENGINE], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     text=True, bufsize=1)
        self.lines = queue.Queue()
        threading.Thread(target=lambda: [self.lines.put(line.strip()) for line in self.proc.stdout],
                         daemon=True).start()
        self.send("uci")
        self.handshake = self.until("uciok")

    def tearDown(self):
        self.send("quit")
        self.proc.wait(timeout=10)
        self.proc.stdin.close()
        self.proc.stdout.close()

    def send(self, command):
        self.proc.stdin.write(command + "\n")
        self.proc.stdin.flush()

    def until(self, prefix):
        result = []
        while True:
            line = self.lines.get(timeout=15)
            result.append(line)
            if line.startswith(prefix):
                return result

    def search(self, position, go):
        self.send("position " + position)
        self.send("go " + go)
        return self.until("bestmove ")

    def batches(self, output, count):
        infos = [line for line in output if line.startswith("info depth ")]
        self.assertEqual(len(infos) % count, 0, output)
        batches = [infos[i:i + count] for i in range(0, len(infos), count)]
        for batch in batches:
            parsed = [re.search(r"depth (\d+).* multipv (\d+) score (cp|mate) (-?\d+).* pv (\S+)", line)
                      for line in batch]
            self.assertTrue(all(parsed), batch)
            self.assertEqual([int(m[2]) for m in parsed], list(range(1, count + 1)))
            self.assertEqual(len({m[1] for m in parsed}), 1)
            self.assertEqual(len({m[5] for m in parsed}), count)
            def value(m):
                score = int(m[4])
                return score if m[3] == "cp" else (100000 - score if score > 0 else -100000 - score)
            values = [value(m) for m in parsed]
            self.assertEqual(values, sorted(values, reverse=True))
        return batches

    def test_depths_and_default(self):
        self.assertIn("option name MultiPV type spin default 1 min 1 max 256", self.handshake)
        default = self.search("startpos", "depth 2")
        self.assertTrue(any(" pv " in line and " multipv " not in line for line in default))
        self.send("setoption name MultiPV value 4")
        output = self.search("startpos", "depth 4")
        batches = self.batches(output, 4)
        self.assertEqual([int(re.search(r"depth (\d+)", b[0])[1]) for b in batches], [1, 2, 3, 4])
        self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])
        self.send("setoption name MultiPV value 1")
        restored = self.search("startpos", "depth 2")
        self.assertTrue(any(" pv " in line and " multipv " not in line for line in restored))

    def test_fewer_terminal_and_960(self):
        self.send("setoption name MultiPV value 256")
        output = self.search("fen 7k/8/5K2/8/8/8/8/6R1 b - - 0 1", "depth 2")
        batches = self.batches(output, 1)
        self.assertTrue(batches)
        self.assertEqual(output[-1], "bestmove h8h7")
        output = self.search("fen 7k/6Q1/6K1/8/8/8/8/8 b - - 0 1", "depth 2")
        self.assertEqual(output[-1], "bestmove 0000")
        self.send("setoption name UCI_Chess960 value true")
        output = self.search("fen 4k3/8/8/8/8/8/8/RK5R w AH - 0 1", "depth 1")
        roots = {line.split(" pv ")[1].split()[0] for line in output if " multipv " in line}
        self.assertIn("b1h1", roots)
        self.assertIn("b1a1", roots)
        self.batches(output, len(roots))

    def test_limits_stop_and_threads(self):
        self.send("setoption name MultiPV value 3")
        self.send("setoption name Threads value 2")
        output = self.search("startpos", "depth 3")
        batches = self.batches(output, 3)
        self.assertEqual(len(batches), 3)
        self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])
        for limit in ("nodes 1", "softnodes 1", "movetime 1"):
            output = self.search("startpos", limit)
            batches = self.batches(output, 3)
            self.assertTrue(batches)
            self.assertIn("depth 1 ", batches[0][0])
            self.assertNotEqual(output[-1], "bestmove 0000")
            self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])
        self.send("position startpos")
        self.send("go infinite")
        first = self.until("info depth ")
        self.send("stop")
        output = first + self.until("bestmove ")
        batches = self.batches(output, 3)
        self.assertTrue(batches)
        self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])

    def test_limit_and_immediate_stop_races(self):
        self.send("setoption name MultiPV value 20")
        self.send("setoption name Threads value 4")
        legal = {f"{file}2{file}{rank}" for file in "abcdefgh" for rank in "34"}
        legal.update({"b1a3", "b1c3", "g1f3", "g1h3"})
        for _ in range(5):
            output = self.search("startpos", "nodes 1")
            batches = self.batches(output, 20)
            self.assertEqual(len(batches), 1)
            self.assertIn("depth 1 ", batches[0][0])
            self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])
        for _ in range(10):
            self.send("position startpos")
            self.send("go infinite")
            self.send("stop")
            output = self.until("bestmove ")
            batches = self.batches(output, 20)
            self.assertIn(output[-1].split()[1], legal)
            if batches:
                self.assertEqual(output[-1].split()[1], batches[-1][0].split(" pv ")[1].split()[0])


if __name__ == "__main__":
    unittest.main()
