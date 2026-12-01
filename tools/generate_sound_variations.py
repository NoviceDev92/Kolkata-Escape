#!/usr/bin/env python3
"""
Generate audio variations for Kolkata Escape.
Variations for car horns, traffic collisions, scrapes, gear shifts, and checkpoints.
"""

import os
import math
import wave
import struct
import random

SAMPLE_RATE = 44100
TWO_PI = 2.0 * math.pi

def write_wav(filepath, samples, sample_rate=SAMPLE_RATE):
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    with wave.open(filepath, "w") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        packed = bytearray()
        for s in samples:
            clamped = max(-1.0, min(1.0, s))
            val = int(clamped * 32767.0)
            packed.extend(struct.pack("<h", val))
        wf.writeframes(packed)
    print(f"Generated: {filepath} ({len(samples)/sample_rate:.2f}s)")

def generate_white_noise(n):
    return [random.uniform(-1.0, 1.0) for _ in range(n)]

def lowpass_filter(samples, cutoff_hz):
    dt = 1.0 / SAMPLE_RATE
    rc = 1.0 / (TWO_PI * cutoff_hz)
    alpha = dt / (rc + dt)
    out = [0.0] * len(samples)
    cur = 0.0
    for i, s in enumerate(samples):
        cur += alpha * (s - cur)
        out[i] = cur
    return out

def highpass_filter(samples, cutoff_hz):
    dt = 1.0 / SAMPLE_RATE
    rc = 1.0 / (TWO_PI * cutoff_hz)
    alpha = rc / (rc + dt)
    out = [0.0] * len(samples)
    prev_s = 0.0
    prev_y = 0.0
    for i, s in enumerate(samples):
        y = alpha * (prev_y + s - prev_s)
        out[i] = y
        prev_s = s
        prev_y = y
    return out

# --- 1. Car Horn Variations ---
def make_car_horn_1():
    # Double-tap Kolkata ambassador taxi horn (beep-beep)
    duration = 0.42
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        if t < 0.14:
            env = math.sin(t / 0.14 * math.pi)
        elif 0.19 <= t < 0.33:
            env = math.sin((t - 0.19) / 0.14 * math.pi)
        else:
            env = 0.0
        f1 = 430.0
        f2 = 520.0
        tone = (math.sin(TWO_PI * f1 * t) + 0.35 * math.sin(TWO_PI * f1 * 2 * t) +
                math.sin(TWO_PI * f2 * t) + 0.35 * math.sin(TWO_PI * f2 * 2 * t)) * 0.45 * env * 0.8
        samples.append(tone)
    return samples

def make_car_horn_2():
    # Deep, heavy bus/truck air horn (260 Hz + 325 Hz)
    duration = 0.52
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = min(1.0, t / 0.03) * min(1.0, (duration - t) / 0.05)
        f1 = 260.0
        f2 = 325.0
        tone = (math.sin(TWO_PI * f1 * t) + 0.45 * math.sin(TWO_PI * f1 * 2 * t) +
                math.sin(TWO_PI * f2 * t) + 0.45 * math.sin(TWO_PI * f2 * 2 * t)) * 0.45 * env * 0.85
        samples.append(tone)
    return samples

def make_car_horn_3():
    # High-pitch quick warning tap (510 Hz + 635 Hz)
    duration = 0.32
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = min(1.0, t / 0.015) * min(1.0, (duration - t) / 0.03)
        f1 = 510.0
        f2 = 635.0
        tone = (math.sin(TWO_PI * f1 * t) + 0.3 * math.sin(TWO_PI * f1 * 2 * t) +
                math.sin(TWO_PI * f2 * t) + 0.3 * math.sin(TWO_PI * f2 * 2 * t)) * 0.45 * env * 0.8
        samples.append(tone)
    return samples

# --- 2. Crash Traffic Variations ---
def make_crash_traffic_1():
    # Sharp crumple with metallic clang and sheet metal tearing
    duration = 0.70
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp = lowpass_filter(highpass_filter(noise, 400.0), 3800.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        thud = math.sin(TWO_PI * (120.0 * math.exp(-t * 14.0)) * t) * math.exp(-t * 8.0) * 0.7
        crunch = bp[i] * math.exp(-t * 5.0) * 0.65
        metal = math.sin(TWO_PI * 480.0 * t) * math.exp(-t * 12.0) * 0.3
        samples.append(thud + crunch + metal)
    return samples

def make_crash_traffic_2():
    # Hollow fender smash + heavy bumper rebound
    duration = 0.75
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp = lowpass_filter(highpass_filter(noise, 250.0), 2800.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        thud = math.sin(TWO_PI * (80.0 * math.exp(-t * 8.0)) * t) * math.exp(-t * 5.5) * 0.65
        crunch = bp[i] * math.exp(-t * 4.0) * 0.55
        samples.append(thud + crunch)
    return samples

# --- 3. Crash Scrape Variations ---
def make_crash_scrape_1():
    # Higher screech guardrail friction scrape
    duration = 0.55
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    hp = highpass_filter(noise, 1500.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        screech = math.sin(TWO_PI * (1900.0 + 400.0 * math.sin(TWO_PI * 35.0 * t)) * t) * 0.3
        val = (hp[i] * 0.5 + screech) * math.exp(-t * 4.0) * 0.75
        samples.append(val)
    return samples

def make_crash_scrape_2():
    # Deeper rough concrete friction drag
    duration = 0.65
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp = lowpass_filter(highpass_filter(noise, 800.0), 2200.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        val = bp[i] * math.exp(-t * 3.0) * 0.7
        samples.append(val)
    return samples

# --- 4. Gear Shift Variations ---
def make_gear_shift_1():
    # Sharp mechanical metallic shift
    duration = 0.14
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        val = (math.sin(TWO_PI * (340.0 * math.exp(-t * 35.0)) * t) + random.uniform(-0.3, 0.3) * math.exp(-t * 45.0)) * math.exp(-t * 18.0) * 0.7
        samples.append(val)
    return samples

def make_gear_shift_2():
    # Heavier synchro engagement clunk
    duration = 0.18
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        val = (math.sin(TWO_PI * (220.0 * math.exp(-t * 25.0)) * t) + random.uniform(-0.25, 0.25) * math.exp(-t * 35.0)) * math.exp(-t * 14.0) * 0.7
        samples.append(val)
    return samples

# --- 5. Checkpoint Variation ---
def make_checkpoint_1():
    # Bright rising arpeggio variation (C5 -> E5 -> G5 -> C6)
    duration = 0.50
    notes = [523.25, 659.25, 783.99, 1046.50]
    step = duration / len(notes)
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for idx, f in enumerate(notes):
        start_sample = int(idx * step * SAMPLE_RATE)
        for i in range(start_sample, n):
            t = (i - start_sample) / SAMPLE_RATE
            env = math.exp(-t * 9.5)
            tone = (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 2.0 * t)) * 0.35 * env
            samples[i] += tone
    return [max(-1.0, min(1.0, s)) for s in samples]

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    target_dir = os.path.join(script_dir, "..", "assets", "audio")

    variations = {
        "car_horn_1.wav": make_car_horn_1(),
        "car_horn_2.wav": make_car_horn_2(),
        "car_horn_3.wav": make_car_horn_3(),
        "crash_traffic_1.wav": make_crash_traffic_1(),
        "crash_traffic_2.wav": make_crash_traffic_2(),
        "crash_scrape_1.wav": make_crash_scrape_1(),
        "crash_scrape_2.wav": make_crash_scrape_2(),
        "gear_shift_1.wav": make_gear_shift_1(),
        "gear_shift_2.wav": make_gear_shift_2(),
        "checkpoint_1.wav": make_checkpoint_1(),
    }

    for name, data in variations.items():
        fp = os.path.join(target_dir, name)
        write_wav(fp, data)

    print(f"\nGenerated {len(variations)} variation audio files successfully!")

if __name__ == "__main__":
    main()
