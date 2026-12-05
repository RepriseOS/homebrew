import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from timing import frame_times, read_samples


def trace(rows):
    log = bytearray(struct.pack("<4sI", b"PMT5", len(rows)))
    for tick, frame, work, wait in rows:
        log.extend(
            struct.pack("<6I4HI", tick, frame, 0, work + wait, 0, 0, 0, 0, 0, 0, wait)
        )
    return bytes(log)


class FrameTimesTest(unittest.TestCase):
    def test_idle_callbacks_and_timer_wrap(self):
        start = 2**32 - 20000
        data = trace([(start, 7, 3000, 0), (0, 7, 2000, 8000), (30000, 8, 4000, 0)])
        self.assertEqual(frame_times(data, 1), [(51, 6)])

    def test_partial_frames_at_window_edges(self):
        data = trace(
            [
                (0, 0, 1000, 0),
                (20000, 1, 2000, 0),
                (60000, 2, 2000, 0),
                (100000, 3, 2000, 0),
                (110000, 3, 3000, 0),
            ]
        )
        self.assertEqual(frame_times(data, 0.06), [(40, 2)])

    def test_ring_buffer_starts_at_oldest_retained_callback(self):
        rows = [(n * 1000, n, 10, 0) for n in range(3587)]
        raw = trace(rows[3584:] + rows[3:3584])
        circular = struct.pack("<4sI", b"PMT5", len(rows)) + raw[8:]
        samples = list(read_samples(circular))
        self.assertEqual([s[2] for s in samples], list(range(3, 3587)))


if __name__ == "__main__":
    unittest.main()
