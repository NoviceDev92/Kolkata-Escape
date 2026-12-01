#!/usr/bin/env python3
"""
Procedural High-Fidelity Audio Generator for Kolkata Escape
Generates 16-bit 44.1kHz PCM WAV files for in-game music, engine sound layers,
collisions, interface/menu sounds, checkpoints/laps, ambient city background,
and story/world cues.
"""

import math
import os
import random
import struct
import wave

SAMPLE_RATE = 44100
TWO_PI = 2.0 * math.pi

def write_wav(filename, samples, sample_rate=SAMPLE_RATE):
    os.makedirs(os.path.dirname(filename), exist_ok=True)
    with wave.open(filename, 'wb') as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        packed = bytearray()
        for s in samples:
            val = max(-1.0, min(1.0, s))
            ival = int(val * 32767.0)
            packed.extend(struct.pack('<hh', ival, ival))
        wf.writeframes(packed)
    print(f"Generated {filename} ({len(samples)} stereo frames, {len(samples)/sample_rate:.2f}s)")

def lowpass_filter(samples, cutoff_hz, sample_rate=SAMPLE_RATE):
    rc = 1.0 / (TWO_PI * cutoff_hz)
    dt = 1.0 / sample_rate
    alpha = dt / (rc + dt)
    out = [0.0] * len(samples)
    y = 0.0
    for i, x in enumerate(samples):
        y += alpha * (x - y)
        out[i] = y
    return out

def highpass_filter(samples, cutoff_hz, sample_rate=SAMPLE_RATE):
    rc = 1.0 / (TWO_PI * cutoff_hz)
    dt = 1.0 / sample_rate
    alpha = rc / (rc + dt)
    out = [0.0] * len(samples)
    y = 0.0
    prev_x = samples[0] if samples else 0.0
    for i, x in enumerate(samples):
        y = alpha * (y + x - prev_x)
        prev_x = x
        out[i] = y
    return out

def generate_white_noise(count):
    return [random.uniform(-1.0, 1.0) for _ in range(count)]

def generate_pink_noise(count):
    b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0
    out = [0.0] * count
    for i in range(count):
        white = random.uniform(-1.0, 1.0)
        b0 = 0.99886 * b0 + white * 0.0555179
        b1 = 0.99332 * b1 + white * 0.0750759
        b2 = 0.96900 * b2 + white * 0.1538520
        b3 = 0.86650 * b3 + white * 0.3104856
        b4 = 0.55000 * b4 + white * 0.5329522
        b5 = -0.7616 * b5 - white * 0.0168980
        out[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.11
        b6 = white * 0.115926
    return out

# ==============================================================================
# 1. UI & Menu Sounds
# ==============================================================================
def make_menu_move():
    # Crisp, subtle UI tick
    duration = 0.045
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 90.0)
        freq = 1400.0 - t * 4000.0
        val = math.sin(TWO_PI * freq * t) * 0.35 * env
        samples.append(val)
    return samples

def make_menu_select():
    # Bright 2-tone affirmative confirmation blip (C6 -> G6)
    duration = 0.12
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        if t < 0.05:
            f = 1046.5 # C6
            env = 1.0 - (t / 0.05) * 0.3
        else:
            f = 1567.98 # G6
            env = math.exp(-(t - 0.05) * 25.0)
        val = (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 2.0 * t)) * 0.45 * env
        samples.append(val)
    return samples

def make_menu_back():
    # Soft downward cancel blip (G5 -> C5)
    duration = 0.10
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 784.0 - t * 3500.0
        env = math.exp(-t * 30.0)
        val = math.sin(TWO_PI * f * t) * 0.35 * env
        samples.append(val)
    return samples

def make_menu_slider():
    # Short wooden/analog detent click
    duration = 0.03
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 140.0)
        val = (math.sin(TWO_PI * 880.0 * t) + random.uniform(-0.4, 0.4)) * 0.25 * env
        samples.append(val)
    return samples

def make_game_pause():
    # Whoosh + descending filtered chime
    duration = 0.30
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 7.0)
        f = 600.0 * math.exp(-t * 4.0)
        noise = random.uniform(-0.15, 0.15) * math.sin(math.pi * (t / duration))
        val = (math.sin(TWO_PI * f * t) * 0.4 + noise) * env
        samples.append(val)
    return samples

def make_game_resume():
    # Rising resonant unpause chime
    duration = 0.22
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 12.0)
        f = 440.0 + t * 1800.0
        val = (math.sin(TWO_PI * f * t) + 0.25 * math.sin(TWO_PI * f * 2.0 * t)) * 0.45 * env
        samples.append(val)
    return samples

def make_game_over():
    # Somber brass-like low descending minor chord
    duration = 2.2
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 1.4)
        c = math.sin(TWO_PI * 130.81 * t) # C3
        ef = math.sin(TWO_PI * 155.56 * t) # Eb3
        g = math.sin(TWO_PI * 196.00 * t) # G3
        drone = (c * 0.4 + ef * 0.35 + g * 0.35) * env
        samples.append(drone * 0.6)
    return samples

# ==============================================================================
# 2. Checkpoints, Laps & Objectives
# ==============================================================================
def make_checkpoint():
    # Rewarding electronic 3-note harmonic arpeggio (E5 -> G#5 -> B5 -> E6)
    duration = 0.55
    notes = [659.25, 830.61, 987.77, 1318.51]
    step = duration / len(notes)
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for idx, f in enumerate(notes):
        start_sample = int(idx * step * SAMPLE_RATE)
        for i in range(start_sample, n):
            t = (i - start_sample) / SAMPLE_RATE
            env = math.exp(-t * 9.0)
            tone = (math.sin(TWO_PI * f * t) + 0.35 * math.sin(TWO_PI * f * 2.0 * t)) * 0.35 * env
            samples[i] += tone
    return [max(-1.0, min(1.0, s)) for s in samples]

def make_lap_complete():
    # Bright double pulse fanfare
    duration = 0.45
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        if t < 0.16:
            f = 880.0
            env = math.exp(-t * 12.0)
        else:
            f = 1760.0
            env = math.exp(-(t - 0.16) * 10.0)
        val = (math.sin(TWO_PI * f * t) + 0.2 * math.sin(TWO_PI * f * 3.0 * t)) * 0.5 * env
        samples.append(val)
    return samples

def make_step_complete():
    # Mission step complete: uplifting major 6th flourish
    duration = 0.70
    notes = [523.25, 659.25, 783.99, 1046.50]
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for idx, f in enumerate(notes):
        start_sample = int(idx * 0.11 * SAMPLE_RATE)
        for i in range(start_sample, n):
            t = (i - start_sample) / SAMPLE_RATE
            env = math.exp(-t * 6.5)
            tone = (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 2.0 * t)) * 0.32 * env
            samples[i] += tone
    return [max(-1.0, min(1.0, s)) for s in samples]

def make_pickup_arrived():
    # Radar / sonar beacon ping with reverb-like decay
    duration = 0.60
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 7.0)
        f = 1200.0 * math.exp(-t * 1.5)
        val = math.sin(TWO_PI * f * t) * 0.5 * env
        samples.append(val)
    return samples

def make_race_finish():
    # Brass-style victory fanfare chords
    duration = 1.4
    chords = [
        ([523.25, 659.25, 783.99], 0.0, 0.25),      # C Maj
        ([587.33, 739.99, 880.00], 0.25, 0.25),     # D Maj
        ([659.25, 830.61, 987.77], 0.50, 0.25),     # E Maj
        ([783.99, 987.77, 1174.66, 1567.98], 0.75, 0.65) # G Maj triumph
    ]
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for freqs, start_t, dur in chords:
        start_i = int(start_t * SAMPLE_RATE)
        end_i = min(n, start_i + int(dur * 1.5 * SAMPLE_RATE))
        for i in range(start_i, end_i):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 3.5)
            s = 0.0
            for f in freqs:
                s += (math.sin(TWO_PI * f * t) + 0.4 * math.sin(TWO_PI * f * 2.0 * t) + 0.2 * math.sin(TWO_PI * f * 3.0 * t))
            samples[i] += s * (0.16 / len(freqs)) * env
    return [max(-1.0, min(1.0, s)) for s in samples]

# ==============================================================================
# 3. Vehicle & Engine SFX
# ==============================================================================
def make_engine_loop(base_rpm, duration=2.0):
    # Seamless loopable engine sound synthesized via physical pulse modeling
    # 4-cylinder 4-stroke: 2 power strokes per crankshaft revolution
    # fundamental frequency = RPM * 2 / 60
    f0 = (base_rpm / 60.0) * 2.0
    n = int(SAMPLE_RATE * duration)
    # Ensure exact integer number of cycles for zero click loop
    cycles = round(f0 * duration)
    actual_f0 = cycles / duration
    samples = [0.0] * n

    harmonics = [
        (1.0, 0.55),
        (2.0, 0.35),
        (3.0, 0.25),
        (4.0, 0.20),
        (5.0, 0.15),
        (6.0, 0.10),
        (8.0, 0.08),
        (10.0, 0.05),
        (12.0, 0.03),
    ]

    for i in range(n):
        t = i / SAMPLE_RATE
        val = 0.0
        # Combustion pressure pulses (asymmetric pulse shape)
        phase = (t * actual_f0) % 1.0
        # Cylinder stroke waveform with sub-harmonic throb
        pulse = math.sin(TWO_PI * phase) + 0.5 * math.sin(TWO_PI * phase * 2.0)
        # Add exhaust rumble noise
        exhaust_noise = (random.random() * 2.0 - 1.0) * 0.08
        val = pulse * 0.45 + exhaust_noise
        for h, amp in harmonics:
            val += math.sin(TWO_PI * actual_f0 * h * t) * amp * 0.15
        samples[i] = val

    # Subtle lowpass
    cutoff = min(2400.0, base_rpm * 1.5)
    samples = lowpass_filter(samples, cutoff)
    # Normalize
    peak = max(abs(s) for s in samples) or 1.0
    return [s / peak * 0.70 for s in samples]

def make_car_horn():
    # Indian street vehicle dual-tone loud blast: F4 (349 Hz) + A4 (440 Hz) with rich overtones
    duration = 0.48
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        # Envelope: fast attack, sustained, fast release
        if t < 0.02:
            env = t / 0.02
        elif t > duration - 0.04:
            env = (duration - t) / 0.04
        else:
            env = 1.0

        f1 = 415.0 # G#4 / A4 dual trumpet horn
        f2 = 500.0 # B4
        tone1 = math.sin(TWO_PI * f1 * t) + 0.4 * math.sin(TWO_PI * f1 * 2 * t) + 0.2 * math.sin(TWO_PI * f1 * 3 * t)
        tone2 = math.sin(TWO_PI * f2 * t) + 0.4 * math.sin(TWO_PI * f2 * 2 * t) + 0.2 * math.sin(TWO_PI * f2 * 3 * t)
        val = (tone1 * 0.45 + tone2 * 0.45) * env * 0.8
        samples.append(val)
    return samples

def make_tire_skid():
    # Seamless loopable tire skid / asphalt screech
    duration = 1.2
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    # Bandpass filter around 1100-2400 Hz for rubber friction screech
    hp = highpass_filter(noise, 850.0)
    bp = lowpass_filter(hp, 2600.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        # Modulation from tire tread vibration
        mod = 0.7 + 0.3 * math.sin(TWO_PI * 45.0 * t)
        val = bp[i] * mod * 0.55
        samples.append(val)
    return samples

def make_gear_shift():
    # Mechanical gear clunk + pneumatic / synchro engagement
    duration = 0.16
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env1 = math.exp(-t * 55.0)
        env2 = math.exp(-max(0.0, t - 0.04) * 60.0)
        clunk = math.sin(TWO_PI * 180.0 * t) * env1 * 0.6
        click = (math.sin(TWO_PI * 1450.0 * t) + random.uniform(-0.3, 0.3)) * env2 * 0.4
        samples.append((clunk + click) * 0.7)
    return samples

def make_engine_stall():
    # Cough, sputter and sudden shutdown
    duration = 0.75
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        rpm = 800.0 * math.exp(-t * 4.5)
        f = (rpm / 60.0) * 2.0
        env = math.exp(-t * 4.0)
        chug = math.sin(TWO_PI * f * t) * (1.0 + 0.5 * math.sin(TWO_PI * (f*0.5) * t))
        sputter = random.uniform(-0.3, 0.3) * math.exp(-t * 6.0)
        samples.append((chug * 0.5 + sputter) * env * 0.7)
    return samples

# ==============================================================================
# 4. Collisions & Impacts
# ==============================================================================
def make_crash_building():
    # Heavy masonry/concrete + car chassis smash: punchy transient, sub thud, mid crunch, debris tail
    duration = 0.78
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    low_rubble = lowpass_filter(noise, 750.0)
    mid_crunch = lowpass_filter(highpass_filter(noise, 450.0), 2600.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        snap = math.tanh((noise[i] * 1.4 + math.sin(TWO_PI * 240.0 * t)) * 2.0) * math.exp(-t * 65.0) * 0.75
        sub = math.sin(TWO_PI * (92.0 * math.exp(-t * 14.0) + 28.0) * t) * math.exp(-t * 6.8) * 0.80
        crunch = mid_crunch[i] * math.exp(-t * 9.0) * 0.70
        rubble = low_rubble[i] * math.exp(-t * 4.5) * 0.55
        rattle = math.sin(TWO_PI * 195.0 * t) * math.exp(-max(0.0, t - 0.04) * 14.0) * 0.22
        val = math.tanh((snap + sub + crunch + rubble + rattle) * 1.1) * 0.90
        samples.append(val)
    return samples

def make_crash_tree():
    # Snapping timber branches + deep trunk impact
    duration = 0.65
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    hp = highpass_filter(noise, 600.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        trunk = math.sin(TWO_PI * (110.0 * math.exp(-t * 15.0)) * t) * math.exp(-t * 9.0) * 0.6
        branch = hp[i] * math.exp(-t * 7.0) * 0.5
        # Wood splinter clicks
        splinter = (random.random() > 0.985) * random.uniform(0.3, 0.7) * math.exp(-t * 6.0)
        samples.append(trunk + branch + splinter)
    return samples

def make_crash_lamppost():
    # Hollow metal tubular ring and clang
    duration = 0.85
    n = int(SAMPLE_RATE * duration)
    samples = []
    # Metal pipe modal resonances: ~320Hz, ~780Hz, ~1420Hz, ~2150Hz
    partials = [(320.0, 0.6, 6.0), (780.0, 0.45, 8.0), (1420.0, 0.35, 11.0), (2150.0, 0.2, 15.0)]
    for i in range(n):
        t = i / SAMPLE_RATE
        val = 0.0
        for freq, amp, decay in partials:
            val += math.sin(TWO_PI * freq * t) * amp * math.exp(-t * decay)
        impact = random.uniform(-0.5, 0.5) * math.exp(-t * 40.0)
        samples.append((val + impact) * 0.65)
    return samples

def make_crash_traffic():
    # Car-on-car metal crunch, bumper snap, sheet metal crumple & panel ring
    duration = 0.80
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp = lowpass_filter(highpass_filter(noise, 320.0), 3400.0)
    hi = highpass_filter(noise, 2400.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        snap = noise[i] * math.exp(-t * 55.0) * 0.70
        thud = math.sin(TWO_PI * (105.0 * math.exp(-t * 13.0) + 32.0) * t) * math.exp(-t * 6.5) * 0.72
        crunch = bp[i] * math.exp(-t * 5.2) * 0.70
        metal = (math.sin(TWO_PI * 340.0 * t) * 0.35 + math.sin(TWO_PI * 590.0 * t) * 0.22) * math.exp(-t * 16.0)
        debris = hi[i] * math.exp(-t * 11.0) * 0.32
        samples.append(math.tanh((snap + thud + crunch + metal + debris) * 1.1) * 0.90)
    return samples

def make_crash_scrape():
    # Gritty metallic scraping against concrete wall (band-limited friction + chatter)
    duration = 0.42
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp1 = lowpass_filter(highpass_filter(noise, 700.0), 2800.0)
    bp2 = lowpass_filter(highpass_filter(noise, 2400.0), 5200.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = min(1.0, t / 0.015) * math.exp(-t * 4.2)
        chatter = 0.65 + 0.35 * math.sin(TWO_PI * 38.0 * t)
        val = (bp1[i] * 0.75 + bp2[i] * 0.45) * chatter * env * 0.80
        samples.append(math.tanh(val))
    return samples

def make_crash_landing():
    # Suspension bottom out, deep chassis thud + tire chirp
    duration = 0.40
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        sub = math.sin(TWO_PI * (60.0 * math.exp(-t * 14.0)) * t) * math.exp(-t * 8.0) * 0.8
        chirp = math.sin(TWO_PI * (1800.0 - t * 4000.0) * t) * math.exp(-t * 28.0) * 0.35
        samples.append((sub + chirp) * 0.75)
    return samples

def make_crash_prop():
    # Plastic/metal barricade clatter
    duration = 0.45
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        clatter = (math.sin(TWO_PI * 450.0 * t) + math.sin(TWO_PI * 880.0 * t) + random.uniform(-0.4, 0.4)) * math.exp(-t * 15.0) * 0.5
        samples.append(clatter)
    return samples

def make_glass_shatter():
    # Tempered auto safety glass explosion and cascading crystal shards
    duration = 0.70
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    hp = highpass_filter(noise, 2800.0)
    samples = []
    # Glass resonant frequencies: ~3400Hz, ~5200Hz, ~7800Hz
    partials = [(3400.0, 0.3), (5200.0, 0.25), (7800.0, 0.15)]
    for i in range(n):
        t = i / SAMPLE_RATE
        shards = hp[i] * math.exp(-t * 6.0) * 0.6
        chime = 0.0
        for f, a in partials:
            chime += math.sin(TWO_PI * f * t) * a * math.exp(-t * 8.0)
        samples.append((shards + chime) * 0.7)
    return samples

# ==============================================================================
# 5. Background Ambience & Music
# ==============================================================================
def make_ambient_city(duration=6.0):
    # Seamless loopable outdoor city background: low traffic hum, wind gusts, urban breath
    n = int(SAMPLE_RATE * duration)
    pink = generate_pink_noise(n)
    low_rumble = lowpass_filter(pink, 180.0)
    wind_raw = generate_white_noise(n)
    wind = lowpass_filter(highpass_filter(wind_raw, 200.0), 750.0)

    samples = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        # Gentle rolling wind gust envelope
        gust = 0.6 + 0.4 * math.sin(TWO_PI * (1.0 / duration) * t)
        rumble = low_rumble[i] * 0.45
        breeze = wind[i] * gust * 0.25
        samples[i] = rumble + breeze
    return samples

def make_ambient_intro(duration=6.0):
    # Atmospheric tension drone, alien shimmer, and ominous low pulse
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        # Low drone C2 (65.4 Hz) + G2 (98.0 Hz)
        d1 = math.sin(TWO_PI * 65.4 * t) * 0.35
        d2 = math.sin(TWO_PI * 98.0 * t) * 0.25
        # Alien shimmer / frequency beating (440Hz + 443Hz)
        shimmer = (math.sin(TWO_PI * 440.0 * t) + math.sin(TWO_PI * 443.0 * t)) * 0.08
        pulse = 0.7 + 0.3 * math.sin(TWO_PI * 0.5 * t)
        samples[i] = (d1 + d2 + shimmer) * pulse
    return samples

def make_music_menu(duration=8.0):
    # Eerie, stylish dark synthwave menu theme (loopable)
    # Bassline in C minor, pulsing arpeggio, subtle rhythmic kick
    bpm = 110.0
    beat_dur = 60.0 / bpm
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n

    # Chords (C min, Ab Maj, Eb Maj, Bb Maj)
    progression = [
        ([130.81, 155.56, 196.00], 2.0), # Cm
        ([103.83, 130.81, 155.56], 2.0), # Ab
        ([155.56, 196.00, 233.08], 2.0), # Eb
        ([116.54, 146.83, 174.61], 2.0), # Bb
    ]

    cur_time = 0.0
    for notes, dur in progression:
        start_i = int(cur_time * SAMPLE_RATE)
        end_i = min(n, int((cur_time + dur) * SAMPLE_RATE))
        for i in range(start_i, end_i):
            t = (i - start_i) / SAMPLE_RATE
            env = 0.85 + 0.15 * math.sin(TWO_PI * 2.0 * t)
            pad = 0.0
            for f in notes:
                pad += math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 2.0 * t)
            samples[i] += pad * (0.12 / len(notes)) * env
        cur_time += dur

    # Add pulsing 16th-note synth arpeggio
    arp_notes = [261.63, 311.13, 392.00, 523.25, 392.00, 311.13, 261.63, 196.00]
    arp_step = beat_dur / 4.0
    num_steps = int(duration / arp_step)
    for step in range(num_steps):
        f = arp_notes[step % len(arp_notes)]
        start_i = int(step * arp_step * SAMPLE_RATE)
        dur_samples = int(arp_step * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 22.0)
            tone = (math.sin(TWO_PI * f * t) + 0.25 * math.sin(TWO_PI * f * 2.0 * t)) * env * 0.18
            samples[i] += tone

    # Add soft sub-bass kick on 1 and 3 of every bar
    kick_step = beat_dur
    for step in range(int(duration / kick_step)):
        if step % 2 == 0:
            start_i = int(step * kick_step * SAMPLE_RATE)
            dur_samples = int(0.20 * SAMPLE_RATE)
            for i in range(start_i, min(n, start_i + dur_samples)):
                t = (i - start_i) / SAMPLE_RATE
                env = math.exp(-t * 18.0)
                f = 110.0 * math.exp(-t * 22.0)
                samples[i] += math.sin(TWO_PI * f * t) * env * 0.35

    # Normalize
    peak = max(abs(s) for s in samples) or 1.0
    return [s / peak * 0.75 for s in samples]

def make_music_gameplay(duration=8.0):
    # High-intensity survival action soundtrack: driving bass, punchy rhythm, synth leads
    bpm = 128.0
    beat_dur = 60.0 / bpm
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n

    # Driving 16th-note rolling bassline in D minor
    d_bass = [73.42, 73.42, 146.83, 73.42, 87.31, 73.42, 110.00, 73.42]
    step_dur = beat_dur / 2.0
    total_steps = int(duration / step_dur)
    for step in range(total_steps):
        f = d_bass[step % len(d_bass)]
        start_i = int(step * step_dur * SAMPLE_RATE)
        dur_samples = int(step_dur * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 14.0)
            tone = (math.sin(TWO_PI * f * t) + 0.5 * math.sin(TWO_PI * f * 2.0 * t)) * env * 0.30
            samples[i] += tone

    # Four-on-the-floor kick
    kick_dur = beat_dur
    for step in range(int(duration / kick_dur)):
        start_i = int(step * kick_dur * SAMPLE_RATE)
        dur_samples = int(0.18 * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 20.0)
            f = 140.0 * math.exp(-t * 25.0)
            samples[i] += math.sin(TWO_PI * f * t) * env * 0.40

    # Snare on 2 and 4
    for step in range(int(duration / kick_dur)):
        if step % 2 == 1:
            start_i = int(step * kick_dur * SAMPLE_RATE)
            dur_samples = int(0.20 * SAMPLE_RATE)
            for i in range(start_i, min(n, start_i + dur_samples)):
                t = (i - start_i) / SAMPLE_RATE
                env = math.exp(-t * 16.0)
                noise = random.uniform(-0.5, 0.5) * env * 0.30
                tone = math.sin(TWO_PI * 220.0 * t) * env * 0.20
                samples[i] += (noise + tone)

    # Urgent synth lead riff
    lead_notes = [587.33, 698.46, 880.00, 1046.50, 880.00, 698.46]
    for step in range(int(duration / beat_dur)):
        f = lead_notes[step % len(lead_notes)]
        start_i = int(step * beat_dur * SAMPLE_RATE)
        dur_samples = int(beat_dur * 0.8 * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 5.0)
            tone = (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 3.0 * t)) * env * 0.18
            samples[i] += tone

    peak = max(abs(s) for s in samples) or 1.0
    return [s / peak * 0.80 for s in samples]

def make_music_race(duration=8.0):
    # High-octane arcade racing soundtrack (135 BPM)
    bpm = 135.0
    beat_dur = 60.0 / bpm
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n

    # Energetic synth arpeggio in F# minor
    fsharp_arp = [185.00, 220.00, 277.18, 369.99, 440.00, 369.99, 277.18, 220.00]
    arp_step = beat_dur / 4.0
    for step in range(int(duration / arp_step)):
        f = fsharp_arp[step % len(fsharp_arp)]
        start_i = int(step * arp_step * SAMPLE_RATE)
        dur_samples = int(arp_step * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 18.0)
            tone = (math.sin(TWO_PI * f * t) + 0.4 * math.sin(TWO_PI * f * 2.0 * t)) * env * 0.22
            samples[i] += tone

    # Pumping kick on every beat
    for step in range(int(duration / beat_dur)):
        start_i = int(step * beat_dur * SAMPLE_RATE)
        dur_samples = int(0.16 * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 22.0)
            f = 150.0 * math.exp(-t * 30.0)
            samples[i] += math.sin(TWO_PI * f * t) * env * 0.42

    # Hi-hat on every 8th note
    hihat_step = beat_dur / 2.0
    for step in range(int(duration / hihat_step)):
        start_i = int(step * hihat_step * SAMPLE_RATE)
        dur_samples = int(0.04 * SAMPLE_RATE)
        for i in range(start_i, min(n, start_i + dur_samples)):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 80.0)
            samples[i] += random.uniform(-0.35, 0.35) * env

    peak = max(abs(s) for s in samples) or 1.0
    return [s / peak * 0.80 for s in samples]

# ==============================================================================
# 6. World, Railway & Story Cues
# ==============================================================================
def make_crossing_bell():
    # Rhythmic mechanical railway level crossing warning bell
    # Two bell strikes: Ding ... Ding ... Ding
    duration = 1.0
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    strikes = [0.0, 0.5]
    for strike in strikes:
        start_i = int(strike * SAMPLE_RATE)
        for i in range(start_i, n):
            t = (i - start_i) / SAMPLE_RATE
            env = math.exp(-t * 7.0)
            # Bell partials: ~1100Hz, ~1750Hz, ~2450Hz
            tone = (math.sin(TWO_PI * 1100.0 * t) * 0.5 +
                    math.sin(TWO_PI * 1750.0 * t) * 0.3 +
                    math.sin(TWO_PI * 2450.0 * t) * 0.15) * env * 0.6
            samples[i] += tone
    return [max(-1.0, min(1.0, s)) for s in samples]

def make_train_horn():
    # Indian broad gauge electric EMU dual-tone horn (very distinctive)
    duration = 0.95
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = 1.0 if t < duration - 0.08 else (duration - t) / 0.08
        if t < 0.03: env *= (t / 0.03)
        f1 = 311.13 # Eb4
        f2 = 370.00 # F#4
        tone = (math.sin(TWO_PI * f1 * t) * 0.5 + math.sin(TWO_PI * f2 * t) * 0.5 +
                math.sin(TWO_PI * f1 * 2 * t) * 0.25 + math.sin(TWO_PI * f2 * 2 * t) * 0.25)
        samples.append(tone * env * 0.75)
    return samples

def make_train_brake_squeal():
    # High-pitched metal-on-metal steel wheel brake squeal
    duration = 0.90
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.sin(math.pi * (t / duration))
        freq = 3200.0 + 400.0 * math.sin(TWO_PI * 18.0 * t)
        val = math.sin(TWO_PI * freq * t) * env * 0.45
        samples.append(val)
    return samples

def make_train_door_chime():
    # Modern commuter door chime (ascending 2-tone)
    duration = 0.40
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        if t < 0.20:
            f = 587.33
            env = math.exp(-t * 9.0)
        else:
            f = 880.0
            env = math.exp(-(t - 0.20) * 8.0)
        val = math.sin(TWO_PI * f * t) * env * 0.55
        samples.append(val)
    return samples

def make_train_door_beep():
    # Warning beeps before doors close (rapid triple beep)
    duration = 0.55
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for b in [0.0, 0.18, 0.36]:
        start_i = int(b * SAMPLE_RATE)
        end_i = min(n, start_i + int(0.09 * SAMPLE_RATE))
        for i in range(start_i, end_i):
            t = (i - start_i) / SAMPLE_RATE
            samples[i] += math.sin(TWO_PI * 1760.0 * t) * 0.5
    return samples

def make_distant_explosion():
    # Heavy low frequency shockwave and long subsonic rumble
    duration = 1.8
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    low_noise = lowpass_filter(noise, 220.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        boom = math.sin(TWO_PI * (95.0 * math.exp(-t * 6.0)) * t) * math.exp(-t * 3.5) * 0.7
        rumble = low_noise[i] * math.exp(-t * 2.2) * 0.6
        samples.append(boom + rumble)
    return samples

def make_siren():
    # Emergency civil defense / air raid siren wail
    duration = 2.4
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        # Oscillates between 450Hz and 750Hz over a 2-second cycle
        f = 600.0 + 150.0 * math.sin(TWO_PI * 0.5 * t)
        val = (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * f * 2.0 * t)) * 0.55
        samples.append(val)
    return samples

def make_phone_ring():
    # Mobile phone ringtone chime (Prof. Sen's call)
    duration = 1.2
    n = int(SAMPLE_RATE * duration)
    samples = [0.0] * n
    for burst in [0.0, 0.55]:
        start_i = int(burst * SAMPLE_RATE)
        end_i = min(n, start_i + int(0.40 * SAMPLE_RATE))
        for i in range(start_i, end_i):
            t = (i - start_i) / SAMPLE_RATE
            # Dual electronic ring tones: 853 Hz + 960 Hz
            tone = (math.sin(TWO_PI * 853.0 * t) + math.sin(TWO_PI * 960.0 * t)) * 0.35
            samples[i] += tone
    return samples

def make_portal_open():
    # Sci-fi alien dimensional portal sound: sweeping frequencies and energy hum
    duration = 1.6
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 120.0 + 1200.0 * (1.0 - math.exp(-t * 2.0))
        mod = math.sin(TWO_PI * 15.0 * t) * 50.0
        val = math.sin(TWO_PI * (f + mod) * t) * math.sin(math.pi * (t / duration)) * 0.65
        samples.append(val)
    return samples

def make_shockwave():
    # Sub-bass pressure wave
    duration = 1.2
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 45.0 * math.exp(-t * 2.0)
        env = math.exp(-t * 2.5)
        val = math.sin(TWO_PI * f * t) * env * 0.85
        samples.append(val)
    return samples

def make_tremor():
    # Earth vibration / deep ground shaking
    duration = 1.8
    n = int(SAMPLE_RATE * duration)
    noise = generate_pink_noise(n)
    sub = lowpass_filter(noise, 85.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        rumble = math.sin(TWO_PI * 32.0 * t) * 0.4
        val = (sub[i] * 0.6 + rumble) * math.sin(math.pi * (t / duration))
        samples.append(val)
    return samples

def make_birds():
    # Flock of startled birds / pigeons fluttering wings
    duration = 0.90
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    bp = lowpass_filter(highpass_filter(noise, 800.0), 3400.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        # Flapping modulation ~14 Hz
        flap = 0.5 + 0.5 * math.sin(TWO_PI * 14.0 * t)
        val = bp[i] * flap * math.exp(-t * 3.0) * 0.55
        samples.append(val)
    return samples

def make_ship_pass():
    # Massive mothership / carrier overhead flyby
    duration = 2.8
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.sin(math.pi * (t / duration))
        # Deep turbine drone + Doppler sweep
        f = 85.0 - (t / duration) * 25.0
        drone = (math.sin(TWO_PI * f * t) + 0.4 * math.sin(TWO_PI * (f * 1.5) * t)) * env * 0.75
        samples.append(drone)
    return samples

def make_nitro_burst():
    # High-pressure gas discharge
    duration = 0.55
    n = int(SAMPLE_RATE * duration)
    noise = generate_white_noise(n)
    hp = highpass_filter(noise, 1500.0)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 6.0)
        samples.append(hp[i] * env * 0.70)
    return samples

def make_coin_pickup():
    # Bright coin collection chime
    duration = 0.18
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 1318.51 # E6
        env = math.exp(-t * 22.0)
        samples.append(math.sin(TWO_PI * f * t) * env * 0.45)
    return samples

def make_emp_pulse():
    # EMP electrical blast and distortion
    duration = 0.65
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 5.0)
        f = 220.0 + random.uniform(-40.0, 40.0)
        samples.append(math.sin(TWO_PI * f * t) * env * 0.65)
    return samples

def make_emp_counter():
    # EMP counter shield deflection
    duration = 0.35
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * 12.0)
        f = 784.0 + t * 2000.0
        samples.append(math.sin(TWO_PI * f * t) * env * 0.55)
    return samples

def make_countdown_beep(is_go):
    duration = 0.30 if is_go else 0.15
    f = 880.0 if is_go else 440.0
    n = int(SAMPLE_RATE * duration)
    samples = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * (10.0 if is_go else 18.0))
        samples.append(math.sin(TWO_PI * f * t) * env * (0.6 if is_go else 0.45))
    return samples

# ==============================================================================
# Main Generation Routine
# ==============================================================================
def main():
    target_dir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "audio")
    os.makedirs(target_dir, exist_ok=True)
    print(f"Generating audio assets into: {target_dir}")

    sounds = {
        # Music & Ambience
        "music_menu.wav": make_music_menu(),
        "music_gameplay.wav": make_music_gameplay(),
        "music_race.wav": make_music_race(),
        "ambient_city.wav": make_ambient_city(),
        "ambient_intro.wav": make_ambient_intro(),

        # Vehicle & Engine
        "engine_idle.wav": make_engine_loop(900.0),
        "engine_low.wav": make_engine_loop(2000.0),
        "engine_mid.wav": make_engine_loop(3600.0),
        "engine_high.wav": make_engine_loop(6200.0),
        "car_horn.wav": make_car_horn(),
        "tire_skid.wav": make_tire_skid(),
        "gear_shift.wav": make_gear_shift(),
        "engine_stall.wav": make_engine_stall(),

        # Collisions
        "crash_building.wav": make_crash_building(),
        "crash_tree.wav": make_crash_tree(),
        "crash_lamppost.wav": make_crash_lamppost(),
        "crash_traffic.wav": make_crash_traffic(),
        "crash_scrape.wav": make_crash_scrape(),
        "crash_landing.wav": make_crash_landing(),
        "crash_prop.wav": make_crash_prop(),
        "glass_shatter.wav": make_glass_shatter(),

        # Checkpoints & Objectives
        "checkpoint.wav": make_checkpoint(),
        "lap_complete.wav": make_lap_complete(),
        "sfx_step_complete.wav": make_step_complete(),
        "sfx_pickup_arrived.wav": make_pickup_arrived(),
        "race_finish.wav": make_race_finish(),

        # UI & Menu
        "menu_move.wav": make_menu_move(),
        "menu_select.wav": make_menu_select(),
        "menu_back.wav": make_menu_back(),
        "menu_slider.wav": make_menu_slider(),
        "game_pause.wav": make_game_pause(),
        "game_resume.wav": make_game_resume(),
        "game_over.wav": make_game_over(),

        # World, Railway & Story
        "sfx_crossing_bell.wav": make_crossing_bell(),
        "sfx_train_horn.wav": make_train_horn(),
        "sfx_train_brake_squeal.wav": make_train_brake_squeal(),
        "sfx_train_door_chime.wav": make_train_door_chime(),
        "sfx_train_door_beep.wav": make_train_door_beep(),
        "sfx_distant_explosion.wav": make_distant_explosion(),
        "sfx_siren.wav": make_siren(),
        "phone_ring.wav": make_phone_ring(),
        "portal_open.wav": make_portal_open(),
        "shockwave.wav": make_shockwave(),
        "tremor.wav": make_tremor(),
        "birds.wav": make_birds(),
        "ship_pass.wav": make_ship_pass(),
        "nitro_burst.wav": make_nitro_burst(),
        "coin_pickup.wav": make_coin_pickup(),
        "purchase_success.wav": make_menu_select(),
        "emp_pulse.wav": make_emp_pulse(),
        "emp_counter.wav": make_emp_counter(),
        "insufficient_coins.wav": make_menu_back(),
        "countdown_beep.wav": make_countdown_beep(False),
        "countdown_go.wav": make_countdown_beep(True),
    }

    for name, data in sounds.items():
        filepath = os.path.join(target_dir, name)
        write_wav(filepath, data)

    print(f"\nSuccessfully generated {len(sounds)} audio assets!")

if __name__ == "__main__":
    main()
