#!/usr/bin/env python3
"""hold_check.py - Comprueba el sonido de hold (src/hold_sound.cpp) en una corrida con PAD_BOT.

Uso:  python tools/hold_check.py work/run/<tag>.err.log <mezcla.f32> <hold.f32>

<mezcla.f32> es AUDIO_WAV (la mezcla final, f32le estereo 48 kHz, con <mezcla.f32>.qpc: el QPC de cada bloque de 256
frames) y <hold.f32> es REFINE_HOLD_WAV (solo el sonido de hold, bloque a bloque con la mezcla). Del log salen los
"[BOT] hold" y "[BOT] release" (QPC en segundos: cuando el bot aprieta y suelta cada hold).

Dice, por cada hold del bot: cuando empieza y acaba a sonar el hold (ms respecto al bot; el bloque sale del mezclador
antes de oirse, la cola del dispositivo son ~30 ms mas para los dos sonidos del juego y este por igual), su nivel y el
de la mezcla. Y cuanto suena fuera de los holds (deberia ser 0, salvo la cola de 50 ms al soltar).
"""
import math
import re
import struct
import sys

BLOCK = 256
RATE = 48000


def blocks_rms(path):
    data = open(path, 'rb').read()
    n = len(data) // (BLOCK * 2 * 4)
    out = []
    for b in range(n):
        v = struct.unpack_from('<%df' % (BLOCK * 2), data, b * BLOCK * 8)
        out.append(math.sqrt(sum(x * x for x in v) / len(v)))
    return out


def db(x):
    return 20 * math.log10(x) if x > 1e-9 else -180.0


def main():
    log, mix_path, hold_path = sys.argv[1:4]
    qpc_raw = open(mix_path + '.qpc', 'rb').read()
    # La frecuencia del QPC: la del log de main.cpp no se imprime; en Windows 10 es 10 MHz.
    freq = 10_000_000
    qpc = [q / freq for q in struct.unpack('<%dq' % (len(qpc_raw) // 8), qpc_raw)]
    mix = blocks_rms(mix_path)
    hold = blocks_rms(hold_path)
    n = min(len(qpc), len(mix), len(hold))
    print('bloques: mezcla %d, hold %d, qpc %d' % (len(mix), len(hold), len(qpc)))
    holds = []
    pending = None
    for line in open(log, encoding='utf-8', errors='replace'):
        m = re.match(r'\[BOT\] (hold|release) t=([\d.]+) type=(\d+)', line)
        if not m:
            continue
        if m.group(1) == 'hold':
            pending = (float(m.group(2)), int(m.group(3)))
        elif pending:
            holds.append((pending[0], float(m.group(2)), pending[1], True))
            pending = None
    if pending:                                  # el ultimo, sin soltar: la corrida se cerro antes
        holds.append((pending[0], qpc[min(len(qpc), len(hold)) - 1], pending[1], False))
    on = [hold[i] > 1e-4 for i in range(n)]
    inside = [False] * n
    print('holds del bot: %d' % len(holds))
    starts, ends = [], []
    for t0, t1, typ, released in holds:
        idx = [i for i in range(n) if t0 - 0.1 <= qpc[i] <= t1 + 0.3]
        for i in idx:
            if t0 - 0.05 <= qpc[i] <= t1 + 0.12:
                inside[i] = True
        sounding = [i for i in idx if on[i]]
        if not sounding:
            print('  tipo %2d %.3f-%.3f (%4.0f ms): NO SUENA' % (typ, t0, t1, (t1 - t0) * 1e3))
            continue
        a, b = qpc[sounding[0]], qpc[sounding[-1]]
        h = [hold[i] for i in sounding]
        mm = [mix[i] for i in sounding]
        starts.append((a - t0) * 1e3)
        if released:
            ends.append((b - t1) * 1e3)
        print('  tipo %2d %.3f-%.3f (%4.0f ms): suena %+6.1f ms .. %+6.1f ms, hold %5.1f dB, mezcla %5.1f dB (RMS)%s'
              % (typ, t0, t1, (t1 - t0) * 1e3, (a - t0) * 1e3, (b - t1) * 1e3,
                 db(sum(h) / len(h)), db(sum(mm) / len(mm)), '' if released else ' (sin soltar: fin de la corrida)'))
    outside = sum(1 for i in range(n) if on[i] and not inside[i])
    print('bloques con hold fuera de los holds del bot: %d' % outside)
    if starts:
        s = sorted(starts); e = sorted(ends)
        print('inicio respecto al bot: mediana %+.1f ms (min %+.1f, max %+.1f); fin: mediana %+.1f ms (min %+.1f, max %+.1f)'
              % (s[len(s) // 2], s[0], s[-1], e[len(e) // 2], e[0], e[-1]))
    peak = max(mix[:n]) if n else 0
    print('mezcla: bloque mas fuerte %.1f dB RMS' % db(peak))


if __name__ == '__main__':
    main()
