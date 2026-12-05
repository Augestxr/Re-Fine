/* pose_math.h - the math of a character's pose between two 30 Hz ticks (src/rob_interp.cpp).
 * The game keeps a skeleton as row-major 4x4 float matrices in guest memory (big endian), the
 * translation in [3], [7], [11]: v' = R*S*v + t. Moved here unchanged from rob_interp.cpp (2026-12-02). */
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace pose {

inline float bef(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); v = _byteswap_ulong(v); float f; memcpy(&f, &v, 4); return f; }
inline void  wbef(uint8_t* p, float f) { uint32_t v; memcpy(&v, &f, 4); v = _byteswap_ulong(v); memcpy(p, &v, 4); }

struct Xf { float q[4], t[3], s[3]; int ok; };

inline void decompose(const float* m, Xf& x)
{
    x.t[0] = m[3]; x.t[1] = m[7]; x.t[2] = m[11];
    float c[3][3];                                   /* columns of R*S */
    for (int j = 0; j < 3; j++) {
        c[j][0] = m[j]; c[j][1] = m[4 + j]; c[j][2] = m[8 + j];
        x.s[j] = sqrtf(c[j][0] * c[j][0] + c[j][1] * c[j][1] + c[j][2] * c[j][2]);
    }
    x.ok = x.s[0] > 1e-6f && x.s[1] > 1e-6f && x.s[2] > 1e-6f && m[12] == 0.0f && m[13] == 0.0f &&
           m[14] == 0.0f && m[15] == 1.0f;
    if (!x.ok) return;
    float r[3][3];                                   /* r[row][col] */
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) r[i][j] = c[j][i] / x.s[j];
    const float det = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) -
                      r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) +
                      r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
    if (det < 0.5f) { x.ok = 0; return; }            /* mirrored or sheared: lerp the elements */
    const float tr = r[0][0] + r[1][1] + r[2][2];
    float w, a, b, d;
    if (tr > 0) {
        const float k = sqrtf(tr + 1.0f) * 2;
        w = 0.25f * k; a = (r[2][1] - r[1][2]) / k; b = (r[0][2] - r[2][0]) / k; d = (r[1][0] - r[0][1]) / k;
    } else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) {
        const float k = sqrtf(1.0f + r[0][0] - r[1][1] - r[2][2]) * 2;
        w = (r[2][1] - r[1][2]) / k; a = 0.25f * k; b = (r[0][1] + r[1][0]) / k; d = (r[0][2] + r[2][0]) / k;
    } else if (r[1][1] > r[2][2]) {
        const float k = sqrtf(1.0f + r[1][1] - r[0][0] - r[2][2]) * 2;
        w = (r[0][2] - r[2][0]) / k; a = (r[0][1] + r[1][0]) / k; b = 0.25f * k; d = (r[1][2] + r[2][1]) / k;
    } else {
        const float k = sqrtf(1.0f + r[2][2] - r[0][0] - r[1][1]) * 2;
        w = (r[1][0] - r[0][1]) / k; a = (r[0][2] + r[2][0]) / k; b = (r[1][2] + r[2][1]) / k; d = 0.25f * k;
    }
    const float n = sqrtf(w * w + a * a + b * b + d * d);
    x.q[0] = w / n; x.q[1] = a / n; x.q[2] = b / n; x.q[3] = d / n;
}

inline void compose(const Xf& x, float* m)
{
    const float w = x.q[0], a = x.q[1], b = x.q[2], d = x.q[3];
    const float r[3][3] = {
        {1 - 2 * (b * b + d * d), 2 * (a * b - d * w), 2 * (a * d + b * w)},
        {2 * (a * b + d * w), 1 - 2 * (a * a + d * d), 2 * (b * d - a * w)},
        {2 * (a * d - b * w), 2 * (b * d + a * w), 1 - 2 * (a * a + b * b)}};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) m[4 * i + j] = r[i][j] * x.s[j];
        m[4 * i + 3] = x.t[i];
    }
    m[12] = 0; m[13] = 0; m[14] = 0; m[15] = 1;
}

inline void load16(const uint8_t* p, float* m) { for (int i = 0; i < 16; i++) m[i] = bef(p + 4 * i); }

/* Largest move and turn of any of n matrices between two poses; which matrix gave each, if asked. */
inline void jump(const uint8_t* a, const uint8_t* b, int n, float& max_m, float& max_deg, int* bone_m = nullptr,
                 int* bone_deg = nullptr)
{
    max_m = 0; max_deg = 0;
    if (bone_m) *bone_m = -1;
    if (bone_deg) *bone_deg = -1;
    for (int k = 0; k < n; k++) {
        float ma[16], mb[16];
        load16(a + 64 * k, ma); load16(b + 64 * k, mb);
        Xf xa, xb;
        decompose(ma, xa); decompose(mb, xb);
        const float dx = mb[3] - ma[3], dy = mb[7] - ma[7], dz = mb[11] - ma[11];
        const float dm = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dm > max_m) { max_m = dm; if (bone_m) *bone_m = k; }
        if (xa.ok && xb.ok) {
            float dot = fabsf(xa.q[0] * xb.q[0] + xa.q[1] * xb.q[1] + xa.q[2] * xb.q[2] + xa.q[3] * xb.q[3]);
            if (dot > 1) dot = 1;
            const float deg = 2 * acosf(dot) * 57.29578f;
            if (deg > max_deg) { max_deg = deg; if (bone_deg) *bone_deg = k; }
        }
    }
}

/* out = w[0]*a + w[1]*b + w[2]*c per matrix: rotation as a normalized weighted sum of quaternions (signs matched to
 * b's), translation and scale weighted; a matrix that does not decompose (mirrored, sheared) by its elements. */
inline void blend3(const uint8_t* a, const uint8_t* b, const uint8_t* c, int n, const float w[3], uint8_t* out)
{
    for (int k = 0; k < n; k++) {
        float ma[16], mb[16], mc[16], mo[16];
        load16(a + 64 * k, ma); load16(b + 64 * k, mb); load16(c + 64 * k, mc);
        Xf xa, xb, xc, xo;
        decompose(ma, xa); decompose(mb, xb); decompose(mc, xc);
        if (xa.ok && xb.ok && xc.ok) {
            const float da = xa.q[0] * xb.q[0] + xa.q[1] * xb.q[1] + xa.q[2] * xb.q[2] + xa.q[3] * xb.q[3];
            const float dc = xc.q[0] * xb.q[0] + xc.q[1] * xb.q[1] + xc.q[2] * xb.q[2] + xc.q[3] * xb.q[3];
            const float sa = da < 0 ? -1.0f : 1.0f, sc = dc < 0 ? -1.0f : 1.0f;
            float n2 = 0;
            for (int i = 0; i < 4; i++) { xo.q[i] = w[0] * sa * xa.q[i] + w[1] * xb.q[i] + w[2] * sc * xc.q[i]; n2 += xo.q[i] * xo.q[i]; }
            n2 = sqrtf(n2);
            for (int i = 0; i < 4; i++) xo.q[i] /= n2;
            for (int i = 0; i < 3; i++) {
                xo.t[i] = w[0] * xa.t[i] + w[1] * xb.t[i] + w[2] * xc.t[i];
                xo.s[i] = w[0] * xa.s[i] + w[1] * xb.s[i] + w[2] * xc.s[i];
            }
            compose(xo, mo);
        } else {
            for (int i = 0; i < 16; i++) mo[i] = w[0] * ma[i] + w[1] * mb[i] + w[2] * mc[i];
        }
        for (int i = 0; i < 16; i++) wbef(out + 64 * k + 4 * i, mo[i]);
    }
}

/* The weights of the drawn pose at u (0..1) of the interval from the tick pose p1 to p2, p0 the one before: a cubic
 * through the tick poses (rob_interp.cpp, 2026-11-12, why). */
inline void cubic_w(float u, float w[3])
{
    const float u2 = u * u, u3 = u2 * u, h = (u3 - 2 * u2 + u) * 0.5f;
    w[0] = -h;
    w[1] = (2 * u3 - 3 * u2 + 1) - (u3 - u2);
    w[2] = (-2 * u3 + 3 * u2) + h + (u3 - u2);
}

/* The middle of the skeleton in the world: the mean of the n1 object bones' places through the world matrix, the last
 * one of a pose (n1 + n2 bones, then the world). The point the traces print (REFINE_ROB_TRACE). */
inline void centre(const uint8_t* p, uint32_t n1, uint32_t n2, float out[3])
{
    double c[3] = { 0, 0, 0 };
    float m[16];
    for (uint32_t k = 0; k < n1; k++) {
        load16(p + 64 * k, m);
        c[0] += m[3]; c[1] += m[7]; c[2] += m[11];
    }
    if (n1) for (double& v : c) v /= n1;
    load16(p + 64 * (size_t)(n1 + n2), m);
    for (int k = 0; k < 3; k++) out[k] = (float)(m[4 * k] * c[0] + m[4 * k + 1] * c[1] + m[4 * k + 2] * c[2] + m[4 * k + 3]);
}

/* How far the middle moved from pose a to pose b (metres). A break is a move of the middle that stands out from the
 * tick before: over BREAK_M and over twice (+2 cm) the last one. Senbonzakura at 30 fps (run cut_30, F): dancing moves
 * the middle up to 0.46 m a tick, never twice the tick before (+2 cm) over 5 cm; the cuts that place a character
 * elsewhere move it 0.10-23 m from under 0.04 m (0.098 after 0.039 the closest). It catches what the bone thresholds
 * (0.7 m, 100 deg) let through. */
const float BREAK_M = 0.05f;
inline float centre_move(const uint8_t* a, const uint8_t* b, uint32_t n1, uint32_t n2)
{
    float ca[3], cb[3];
    centre(a, n1, n2, ca); centre(b, n1, n2, cb);
    return sqrtf((cb[0] - ca[0]) * (cb[0] - ca[0]) + (cb[1] - ca[1]) * (cb[1] - ca[1]) + (cb[2] - ca[2]) * (cb[2] - ca[2]));
}
inline bool is_break(float move, float last_move) { return move > BREAK_M && move > 2 * last_move + 0.02f; }

}  // namespace pose
