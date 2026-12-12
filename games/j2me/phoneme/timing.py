"""Decode the phoneME hardware callback log as CSV."""

import argparse
import csv
import heapq
import math
import statistics
import struct
import sys
from pathlib import Path


def read_samples(data):
    magic, count = struct.unpack_from("<4sI", data)
    formats = {
        b"PMT1": "<5I",
        b"PMT2": "<6I",
        b"PMT3": "<6I",
        b"PMT4": "<6I4H",
        b"PMT5": "<6I4HI",
    }
    if magic not in formats:
        raise ValueError("Unknown phoneME timing format")
    sample = struct.Struct(formats[magic])
    capacity = 4096 if magic in (b"PMT3", b"PMT4") else 16384
    if magic == b"PMT5":
        capacity = 3584
    if len(data) != 8 + min(count, capacity) * sample.size:
        raise ValueError("Invalid or incomplete phoneME timing log")
    for callback in range(max(0, count - capacity), count):
        yield (
            callback,
            *sample.unpack_from(data, 8 + callback % capacity * sample.size),
        )


def frame_times(data, seconds):
    """Time between completed host draws of distinct Java frames, in milliseconds."""
    if data[:4] not in (b"PMT4", b"PMT5"):
        raise ValueError("Frame-time summaries require a PMT4 or PMT5 trace")
    previous_tick = previous_frame = previous_draw = None
    clock = work = 0
    intervals = []
    end = 0
    for sample in read_samples(data):
        tick, frame = sample[1:3]
        if previous_tick is not None:
            clock += (tick - previous_tick) & 0xFFFFFFFF
        previous_tick = tick
        callback_us = sum(sample[4:7])
        timer_wait_us = sample[11] if len(sample) > 11 else 0
        work += callback_us - timer_wait_us
        end = clock + callback_us
        if frame != previous_frame:
            if previous_draw is not None and frame and previous_frame:
                intervals.append(
                    (previous_draw, (end - previous_draw) / 1000, work / 1000)
                )
            previous_frame = frame
            previous_draw = end
            work = 0
    cutoff = end - seconds * 1_000_000
    return [(gap, active) for start, gap, active in intervals if start >= cutoff]


def write_frame_summary(writer, data, seconds):
    times = frame_times(data, seconds)
    if not times:
        raise ValueError("No complete presented frames in this window")
    writer.writerow(
        ["metric", "frames", "mean_ms", "p50_ms", "p95_ms", "p99_ms", "max_ms"]
    )
    for label, values in zip(("draw_interval", "active_work"), zip(*times)):
        ordered = sorted(values)
        percentiles = [
            ordered[math.ceil(q * len(ordered) / 100) - 1] for q in (50, 95, 99)
        ]
        metrics = [statistics.mean(values), *percentiles, ordered[-1]]
        writer.writerow([label, len(values), *[round(value, 2) for value in metrics]])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    report = parser.add_mutually_exclusive_group()
    report.add_argument(
        "--last-seconds",
        type=float,
        metavar="N",
        help="summarize the last N seconds of completed draws",
    )
    report.add_argument(
        "--slowest-vm",
        type=int,
        metavar="N",
        help="show the N callbacks with the longest VM duration, longest first",
    )
    args = parser.parse_args()
    writer = csv.writer(sys.stdout)
    data = args.trace.read_bytes()
    if args.last_seconds is not None:
        if not math.isfinite(args.last_seconds) or args.last_seconds <= 0:
            parser.error("--last-seconds must be positive and finite")
        write_frame_summary(writer, data, args.last_seconds)
        sys.exit(0)
    columns = ["callback", "elapsed_us", "java_frame", "held", "vm_us"]
    if data[:4] in (b"PMT2", b"PMT3", b"PMT4", b"PMT5"):
        columns.append("audio_us")
    columns.append("display_us")
    if data[:4] in (b"PMT4", b"PMT5"):
        columns.extend(["compile_ms", "gc_ms", "file_ms", "audio_player_started"])
    if data[:4] == b"PMT5":
        columns.append("timer_wait_us")
    samples = read_samples(data)
    if args.slowest_vm is not None:
        if args.slowest_vm < 1:
            parser.error("--slowest-vm must be positive")
        samples = heapq.nlargest(args.slowest_vm, samples, key=lambda row: row[4])
    writer.writerow(columns)
    writer.writerows(samples)
