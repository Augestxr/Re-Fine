/* Hold sound (2026-11-24): while the player keeps a hold note down in Project DIVA F, a sustained sound plays, as
 * F 2nd does. F has nothing of this: its engine plays the button sound once, at the press.
 *
 * When: the game's own judgement list says so. 0x12CE588 is F's judgement object (src/main.cpp, PAD_BOT): +0x14 the
 * head of its live notes, a note +4 next, +0xC type, +0x10 song seconds left. A hold (types 8-11) comes as two notes,
 * start and end. The start's +0x108 is 0 while it waits, 1 from the frame its press is judged until the button is let
 * go or the end is judged, then 2, and both notes leave the list (run hold_p1, a diff of the judgement object every
 * 5 ms around each hold of PAD_BOT: set 21 ms after the bot's press and 17 ms after its release, one frame at 60 fps).
 * Its +0x118 result is no help: it shows the judgement for one frame only and goes back to 9 (run hold_j2).
 * It is read on the mixing thread of cellAudio, once per block (256 frames, 5.3 ms), whatever the frame rate: the
 * sound starts with the game's own button sound and stops with the game's own release, on the audio clock.
 *
 * What: from rom/sound/button.farc on the user's disc (read through the VFS, so a mod's file wins). By default its
 * cymbal.vag, played from its start: F never loads it, F 2nd loads it in every song (rom/sound/cymbal.farc) and its
 * audio is the same, block for block (runs hold_f2nd_dump2, docs/mejoras.md). ASSUMPTION: that cymbal is F 2nd's hold
 * sound; it is the one sound F 2nd adds in a song. Or a seamless loop made from one of F's nine button sounds.
 * Nothing of the game is in this file.
 *
 * Mixed by patches/0205 (g_port_mix_hook) after the title's ports and before the clip and the master volume.
 * Off in the menu (F1 > Audio > Hold sound) or REFINE_HOLD_SOUND=0: the hook adds nothing and the mix is the game's.
 * Diagnostics, off by default: REFINE_HOLD_LOG=1 prints each start and stop; REFINE_HOLD_WAV=<file> writes this
 * sound alone, block for block with AUDIO_WAV (f32le, stereo, 48 kHz). */
#include "win32_compat.h"

#include <windows.h>
#include <atomic>
#include <mutex>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

extern "C" uint8_t* vm_base;
extern "C" const char* cellGame_title_id_str(void);                 /* cellGame.c: the booted game */
extern "C" int port_in_song(void);                                  /* main.cpp */
extern "C" void (*volatile g_port_mix_hook)(float* stereo, uint32_t frames);   /* cellAudio.c, 0205 */
extern "C" void sys_fs_translate_path(const char* ps3_path, char* host_path, int host_path_size);   /* sys_fs.c */

namespace {

constexpr uint32_t kJudge = 0x012CE588u;        // F's judgement object (src/main.cpp, PAD_BOT)
constexpr uint32_t kSongClock = 0x012CBE48u;    // f32, seconds of song (port_menu.cpp)
constexpr uint32_t kGameSpeed = 0x00C22F50u;    // f32, 0 while the game is stopped (pause menu, loading)
constexpr int kRate = 48000;                    // cellAudio's mix
// Level of the loop at 100 %: its RMS. The game's button sounds peak near -10 dBFS in the mix (run hold_lvl,
// docs/mejoras.md); a sustain a good deal under the hit keeps the hit in front.
constexpr float kLevel = 0.06f;
constexpr float kAttackS = 0.015f, kReleaseS = 0.050f;

uint32_t gu32(uint32_t ea) { return _byteswap_ulong(*(const uint32_t*)(vm_base + ea)); }
float gf32(uint32_t ea) { const uint32_t b = gu32(ea); float f; memcpy(&f, &b, 4); return f; }
bool node_ok(uint32_t p) { return p >= 0x01200000u && p < 0x01400000u; }   // the game's data, never past it
// The addresses above are F's (BLUS31319): with any other game booted nothing is read.
int g_title = -1;                                               // title_state()
int title_state()                                               // -1 not known yet, 1 F, 0 another game
{
    int& f = g_title;
    if (f < 0) { const char* t = cellGame_title_id_str(); if (t && *t) f = !strcmp(t, "BLUS31319"); }
    return f;
}
bool title_known() { return title_state() >= 0; }
bool title_f() { return title_state() > 0; }

struct Loop {
    std::vector<float> s;     // stereo, 48 kHz, plays from 0 and wraps without a seam
    uint32_t frames = 0;
    bool once = false;        // played once from its start (the cymbal), not wrapped
    std::string id;
};

std::atomic<Loop*> g_loop{nullptr};
std::vector<Loop*> g_old;                       // menu thread only: a loop the mixer may still hold is freed later
std::atomic<int> g_on{0}, g_volume{100};
std::atomic<int> g_missing{0};                  // a sound that could not be made: the menu shows a note
int g_log = -1;
FILE* g_wav;

long long qpc() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart; }
double qpc_hz() { static double f; if (!f) { LARGE_INTEGER q; QueryPerformanceFrequency(&q); f = (double)q.QuadPart; } return f; }

// ---------------------------------------------------------------------------------------------------
// The bank. FArc (not compressed, not encrypted): "FArc", the header size, the alignment, then name\0, offset and
// size, big endian, per file. VAG ("VAGp"): a 48-byte header (data size at +0xC, rate at +0x10, channels at +0x1E),
// then PS-ADPCM blocks of 16 bytes, 28 samples each; with two channels the blocks alternate left, right
// (the end flags of both come in pairs, and left and right correlate at 0.70 that way, at -0.17 two blocks apart).
// ---------------------------------------------------------------------------------------------------
uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

bool farc_find(const std::vector<uint8_t>& f, const char* name, const uint8_t** data, uint32_t* size)
{
    if (f.size() < 12 || memcmp(f.data(), "FArc", 4)) return false;
    const size_t end = 8 + (size_t)be32(&f[4]);
    if (end > f.size()) return false;
    for (size_t p = 12; p < end;) {
        const void* z = memchr(&f[p], 0, end - p);
        if (!z) return false;
        const size_t q = (const uint8_t*)z - f.data();
        if (q + 9 > end) return false;
        const uint32_t off = be32(&f[q + 1]), sz = be32(&f[q + 5]);
        if (!strcmp((const char*)&f[p], name)) {
            if ((size_t)off + sz > f.size()) return false;
            *data = &f[off]; *size = sz;
            return true;
        }
        p = q + 9;
    }
    return false;
}

// PS-ADPCM to float stereo at the VAG's rate.
bool vag_decode(const uint8_t* v, uint32_t n, std::vector<float>* out, int* rate)
{
    static const int k[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    if (n < 48 || memcmp(v, "VAGp", 4)) return false;
    const uint32_t size = be32(v + 12);
    *rate = (int)be32(v + 16);
    const int ch = v[0x1E] == 2 ? 2 : 1;
    if (*rate < 8000 || *rate > 96000 || 48 + (size_t)size > n) return false;
    const uint32_t blocks = size / 16 / ch;
    out->assign((size_t)blocks * 28 * 2, 0.0f);
    for (int c = 0; c < ch; c++) {
        int s1 = 0, s2 = 0;
        for (uint32_t b = 0; b < blocks; b++) {
            const uint8_t* blk = v + 48 + ((size_t)b * ch + c) * 16;
            const int sh = blk[0] & 15, f = (blk[0] >> 4) < 5 ? blk[0] >> 4 : 0;
            for (int j = 0; j < 28; j++) {
                int nib = (blk[2 + j / 2] >> ((j & 1) * 4)) & 15;
                if (nib >= 8) nib -= 16;
                int x = (sh <= 12 ? (nib << 12) >> sh : 0) + ((s1 * k[f][0] + s2 * k[f][1]) >> 6);
                x = x < -32768 ? -32768 : x > 32767 ? 32767 : x;
                s2 = s1; s1 = x;
                const float y = x / 32768.0f;
                float* o = &(*out)[((size_t)b * 28 + j) * 2];
                if (ch == 1) o[0] = o[1] = y; else o[c] = y;
            }
            if (blk[1] == 7) break;          // end of the sound (the blocks after it are padding)
        }
    }
    return true;
}

std::vector<float> resample(const std::vector<float>& in, int rate)
{
    if (rate == kRate) return in;
    const size_t n = in.size() / 2, m = (size_t)((double)n * kRate / rate);
    std::vector<float> out(m * 2);
    for (size_t i = 0; i < m; i++) {
        const double x = (double)i * rate / kRate;
        const size_t a = (size_t)x, b = a + 1 < n ? a + 1 : a;
        const float t = (float)(x - a);
        out[i * 2] = in[a * 2] + (in[b * 2] - in[a * 2]) * t;
        out[i * 2 + 1] = in[a * 2 + 1] + (in[b * 2 + 1] - in[a * 2 + 1]) * t;
    }
    return out;
}

// A loop from the steady part of a sound: past the attack (the game has just played that, as the hit), its level
// made even (a button decays fast), a length where the sound best matches itself (a pitched button then wraps in
// phase) and the last 30 ms cross-faded into what came before the start, so the wrap has no seam.
Loop* make_loop(const std::vector<float>& src, const std::string& id)
{
    const size_t n = src.size() / 2;
    float peak = 0;
    for (float x : src) peak = fmaxf(peak, fabsf(x));
    if (peak < 1e-4f || n < kRate / 4) return nullptr;
    size_t onset = 0;
    while (onset < n && fabsf(src[onset * 2]) < 0.05f * peak && fabsf(src[onset * 2 + 1]) < 0.05f * peak) onset++;
    const size_t X = kRate * 30 / 1000;                       // cross-fade
    const size_t start = onset + kRate * 15 / 1000 + X;       // past the attack, with room for the fade before it
    size_t lmin = kRate * 80 / 1000, lmax = kRate * 140 / 1000;   // short: a button falls 20 dB in 200 ms
    if (start + lmax + X > n) { if (start + lmin + X > n) return nullptr; lmax = n - start - X; }
    // Level: RMS in 10 ms windows, smoothed, over everything the loop and its fade use.
    const size_t a = start - X, b = start + lmax + X, w = kRate / 100;
    std::vector<float> env((b - a) / w + 2);
    for (size_t i = 0; i < env.size(); i++) {
        double e = 0; size_t c = 0;
        for (size_t j = a + i * w; j < a + (i + 1) * w && j < n; j++, c++) e += src[j * 2] * src[j * 2] + src[j * 2 + 1] * src[j * 2 + 1];
        env[i] = c ? (float)sqrt(e / (2.0 * c)) : 0.0f;
    }
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 1; i + 1 < env.size(); i++) env[i] = (env[i - 1] + 2 * env[i] + env[i + 1]) / 4;
    auto flat = [&](size_t j, int c) {                         // the sample with its level made even
        const float fi = (float)(j - a) / w - 0.5f;
        const size_t i0 = fi < 0 ? 0 : (size_t)fi;
        const size_t i1 = i0 + 1 < env.size() ? i0 + 1 : i0;
        const float t = fi < 0 ? 0 : fi - (float)i0;
        const float e = env[i0] + (env[i1] - env[i0]) * t;
        return e > 1e-5f ? src[j * 2 + c] / e : 0.0f;
    };
    // Length: the lag where the sound after the start best matches the start (normalized, both channels).
    size_t L = lmin; double best = -2;
    for (size_t lag = lmin; lag <= lmax; lag++) {
        double xy = 0, xx = 0, yy = 0;
        for (size_t j = 0; j < X; j += 2)
            for (int c = 0; c < 2; c++) {
                const double p = flat(start - X + j, c), q = flat(start + lag - X + j, c);
                xy += p * q; xx += p * p; yy += q * q;
            }
        const double r = xy / sqrt(xx * yy + 1e-12);
        if (r > best) { best = r; L = lag; }
    }
    Loop* lp = new Loop;
    lp->id = id; lp->frames = (uint32_t)L;
    lp->s.resize(L * 2);
    double e2 = 0;
    for (size_t i = 0; i < L; i++)
        for (int c = 0; c < 2; c++) {
            float y = flat(start + i, c);
            if (i >= L - X) {                                   // equal power into the sound just before the start
                const float t = (float)(i - (L - X)) / X;
                y = y * cosf(t * 1.5707963f) + flat(start - X + (i - (L - X)), c) * sinf(t * 1.5707963f);
            }
            lp->s[i * 2 + c] = y; e2 += y * y;
        }
    const float g = kLevel / (float)sqrt(e2 / (2.0 * L) + 1e-12);
    for (float& y : lp->s) y *= g;
    fprintf(stderr, "[hold] sound '%s': loop of %.1f ms (match %.2f) from %.1f ms\n", id.c_str(),
            L * 1000.0 / kRate, best, start * 1000.0 / kRate);
    return lp;
}

bool read_file(const char* path, std::vector<uint8_t>* out)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out->resize(n > 0 ? (size_t)n : 0);
    const bool ok = n > 0 && fread(out->data(), 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

// F's own sounds: "cymbal" and "button1".."button9" (the files 0N_buttonN_D3.vag of rom/sound/button.farc).
Loop* load_f(const std::string& id)
{
    std::string file;
    if (id == "cymbal") file = "cymbal.vag";
    else if (id.size() == 7 && !id.compare(0, 6, "button") && id[6] >= '1' && id[6] <= '9')
        file = std::string("0") + id[6] + "_button" + id[6] + "_D3.vag";
    else return nullptr;
    char host[1024] = "";
    sys_fs_translate_path("/dev_bdvd/PS3_GAME/USRDIR/rom/sound/button.farc", host, (int)sizeof host);
    std::vector<uint8_t> farc;
    const uint8_t* v; uint32_t vn; std::vector<float> pcm; int rate;
    if (!read_file(host, &farc) || !farc_find(farc, file.c_str(), &v, &vn) || !vag_decode(v, vn, &pcm, &rate)) {
        fprintf(stderr, "[hold] '%s' not found in %s\n", file.c_str(), host);
        return nullptr;
    }
    std::vector<float> s48 = resample(pcm, rate);
    if (id != "cymbal") return make_loop(s48, id);
    // The cymbal plays as recorded, from its start, at the level the game gives its sounds: the volume of its
    // property.txt (0.7 in F, 0.6 in F 2nd's cymbal.farc) times F's volume_bias 0.8. It falls from -10 dB to -53 dB
    // in 4 s; a hold longer than its 7.75 s is silent after it.
    Loop* lp = new Loop;
    lp->id = id; lp->once = true;
    for (float& y : s48) y *= 0.6f * 0.8f;
    s48.push_back(0.0f); s48.push_back(0.0f);
    lp->frames = (uint32_t)(s48.size() / 2);
    lp->s = std::move(s48);
    fprintf(stderr, "[hold] sound 'cymbal': %.2f s, once\n", lp->frames / (double)kRate);
    return lp;
}

// ---------------------------------------------------------------------------------------------------
// The mixing thread.
// ---------------------------------------------------------------------------------------------------

// The mixer's state (mix and held_types, on the mixing thread), here so that a game switch can start it over.
struct { float gain; uint32_t pos; unsigned long long block; bool was; float last_clock; int still; } g_mix;

// Which hold types (bit 0 = type 8, triangle ... bit 3 = type 11, square) the player holds now, by the game's list.
unsigned held_types()
{
    if (!title_f() || !port_in_song() || gf32(kGameSpeed) == 0.0f) return 0;
    // The song clock must be moving (a pause, a load, the game stopped behind a system screen: silence).
    float& last_clock = g_mix.last_clock; int& still = g_mix.still;
    const float clock = gf32(kSongClock);
    still = clock == last_clock ? still + 1 : 0;
    last_clock = clock;
    if (still > 20) return 0;                                   // ~107 ms; the game moves it at least every 33 ms
    unsigned held = 0;
    uint32_t p = gu32(kJudge + 0x14);
    for (int hops = 0; node_ok(p) && hops < 16; hops++, p = gu32(p + 4)) {
        const uint32_t type = gu32(p + 0xC);
        // left < 0.5: a slot just taken for a new note (1.35 s ahead) may still hold the 1 of its last hold.
        if (type >= 8 && type <= 11 && gu32(p + 0x108) == 1 && gf32(p + 0x10) < 0.5f) held |= 1u << (type - 8);
    }
    return held;
}

void mix(float* out, uint32_t frames)
{
    float& gain = g_mix.gain;
    uint32_t& pos = g_mix.pos;
    unsigned long long& block = g_mix.block;
    bool& was = g_mix.was;
    block++;
    Loop* lp = g_loop.load(std::memory_order_acquire);
    const bool on = g_on.load(std::memory_order_relaxed) != 0;
    const unsigned held = on && lp ? held_types() : 0;
    const bool want = held != 0;
    if (g_log > 0 && want != was)
        fprintf(stderr, "[hold] %s block %llu t=%.3f song %.3f types 0x%X\n", want ? "on" : "off", block,
                qpc() / qpc_hz(), vm_base ? gf32(kSongClock) : 0.0f, held);
    was = want;
    static std::vector<float> mine;
    if (g_wav) mine.assign((size_t)frames * 2, 0.0f);
    if (want || gain > 0.0f) {
        if (gain <= 0.0f) pos = 0;                              // a new hold starts the loop from its start
        const float up = 1.0f / (kAttackS * kRate), down = 1.0f / (kReleaseS * kRate);
        const float vol = g_volume.load(std::memory_order_relaxed) / 100.0f;
        for (uint32_t i = 0; i < frames; i++) {
            gain = want ? fminf(1.0f, gain + up) : fmaxf(0.0f, gain - down);
            const float g = gain * gain * vol;                  // squared: the ramps sound even
            const float l = lp->s[pos * 2] * g, r = lp->s[pos * 2 + 1] * g;
            out[i * 2] += l; out[i * 2 + 1] += r;
            if (g_wav) { mine[i * 2] = l; mine[i * 2 + 1] = r; }
            if (++pos >= lp->frames) pos = lp->once ? lp->frames - 1 : 0;   // once: the last frame is silence
        }
    }
    if (g_wav) fwrite(mine.data(), sizeof(float), mine.size(), g_wav);
}

// What the menu asked for, applied by apply() once the booted game is known (it is F, or nothing is loaded).
std::mutex g_cfg_lock;
struct { bool set, on; std::string id; } g_want;
std::string g_have;                                            // the sound the current loop was made from

void apply()                                                    // with g_cfg_lock held
{
    if (!g_want.set || !title_known()) return;
    g_want.set = false;
    const bool on = g_want.on && title_f();
    if (on && g_have != g_want.id) {
        std::string made = g_want.id;
        Loop* lp = load_f(made);
        if (!lp) {
            g_missing = 1;
            fprintf(stderr, "[hold] sound '%s' missing: the default plays\n", made.c_str());
            if (g_have.empty()) { made = "cymbal"; lp = load_f(made); }
        }
        if (lp) {
            g_have = made;
            Loop* old = g_loop.exchange(lp, std::memory_order_acq_rel);
            for (Loop* o : g_old) delete o;                     // swapped at least one change ago: the mixer let go
            g_old.clear();
            if (old) g_old.push_back(old);
        }
    }
    g_on = on;
    g_port_mix_hook = mix;    // installed for good: off, it adds nothing (and REFINE_HOLD_WAV stays block-aligned)
    if (g_log > 0) fprintf(stderr, "[hold] on=%d sound=%s volume=%d\n", (int)on, g_have.c_str(), g_volume.load());
}

}  // namespace

// The menu (port_menu.cpp, apply_live): on/off, which sound, volume in %. The sound is made here, off the mixer, or
// at the first pad read if the booted game is not known yet. REFINE_HOLD_SOUND=0 keeps it off whatever the menu says.
extern "C" int hold_sound_config(int on, const char* id, int volume)
{
    if (g_log < 0) {
        { const char* e = getenv("REFINE_HOLD_LOG"); g_log = e ? atoi(e) : 0; }
        if (const char* w = getenv("REFINE_HOLD_WAV")) g_wav = fopen(w, "wb");
    }
    if (const char* e = getenv("REFINE_HOLD_SOUND")) if (!strcmp(e, "0")) on = 0;
    g_volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    std::lock_guard<std::mutex> l(g_cfg_lock);
    g_want.set = true; g_want.on = on != 0; g_want.id = id;
    apply();
    return 1;
}

// Every pad read of the title (watch() in port_menu.cpp): a sound asked for before the booted game was known.
extern "C" void hold_sound_poll(void)
{
    if (g_want.set) { std::lock_guard<std::mutex> l(g_cfg_lock); apply(); }
}

// 1 once after a sound could not be made (the menu shows its small note).
extern "C" int hold_sound_take_missing(void) { return g_missing.exchange(0); }

// 1 when the booted game is not F: the menu shows the rows as "Coming soon".
extern "C" int hold_sound_unavailable(void) { return title_known() && !title_f(); }

