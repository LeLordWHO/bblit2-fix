// Contorno de desenho animado: separação dos triângulos e regra da borda (ver toon.h)
#include <math.h>
#include "toon.h"

int toon_is_object(int cls) { return cls >= TOON_CLS_MESH2 && cls <= TOON_CLS_MESH4; }

static int keep_cls(int cls) { return cls == TOON_CLS_BLOCK || toon_is_object(cls); }

int toon_collect(const GR_CMD *cmd, int n, const TOON_SRC *src, TOON_TRI *out, int cap) {
    int got = 0, blend = 0, atest = 0, tex2d = 0, mode = 0, vp = -1, ortho = -1, tci = -1, nv = 0;
    unsigned tex = 0;
    float alpha = 1, vtc[3] = { 0, 0, 1 };
    TOON_TRI t;
    int ok = 1, all_obj = 1, low_alpha = 0;
    for (int i = 0; i < n && got < cap; i++) {
        const GR_CMD *c = &cmd[i];
        switch (c->op & ~(unsigned)GR_RAW) {
        case GR_ENABLE: case GR_DISABLE: {
            int on = (c->op & ~(unsigned)GR_RAW) == GR_ENABLE;
            if (c->u[0] == 0x0BE2) blend = on; else if (c->u[0] == 0x0BC0) atest = on; else if (c->u[0] == 0x0DE1) tex2d = on;
            break; }
        case GR_BIND: if (c->u[0] == 0x0DE1) tex = c->u[1]; break;
        case GR_COLOR: alpha = (float)c->d[3]; break;
        case GR_TEXCOORD: tci = i; vtc[0] = (float)c->d[0]; vtc[1] = (float)c->d[1]; vtc[2] = (float)c->d[3]; break;
        case GR_VIEWPORT: vp = i; break;
        case GR_ORTHO: ortho = i; break;
        case GR_BEGIN: mode = (int)c->u[0]; nv = 0; ok = 1; all_obj = 1; low_alpha = 0; break;
        case GR_END: mode = 0; break;
        case GR_VERTEX: {
            if (mode != 4) break;                         // só GL_TRIANGLES
            float p[3] = { (float)c->d[0], (float)c->d[1], (float)c->d[2] };
            int cls = (int)c->d[4];
            if (!keep_cls(cls) || c->d[2] == 0) ok = 0;   // z = 0: sprite ou HUD
            if (!toon_is_object(cls)) all_obj = 0;
            if (alpha < TOON_SOLID_ALPHA) low_alpha = 1;
            if (src && src->pos) src->pos(src->u, i, p);
            float q[3] = { vtc[0], vtc[1], vtc[2] };
            if (src && src->tc && tci >= 0) {
                double d[4];
                src->tc(src->u, tci, p[2], d);
                q[0] = (float)d[0]; q[1] = (float)d[1]; q[2] = (float)d[3];
            }
            for (int k = 0; k < 3; k++) { t.p[nv][k] = p[k]; t.tc[nv][k] = q[k]; }
            if (++nv < 3) break;
            nv = 0;
            if (ok && !(blend && low_alpha)) {
                t.tex = tex2d ? tex : 0; t.obj = (unsigned char)all_obj; t.cut = (unsigned char)atest; t.vp = vp; t.ortho = ortho;
                out[got++] = t;
            }
            ok = 1; all_obj = 1; low_alpha = 0;
            break; }
        default: break;
        }
    }
    return got;
}

int toon_radius(int width_px, int S) {
    int w = width_px < 1 ? 1 : width_px > 6 ? 6 : width_px;
    return w * (S < 1 ? 1 : S);
}

int toon_edge_ref(const unsigned char *mask, const float *dist, int w, int h, int x, int y, int r) {
    if (x < 0 || y < 0 || x >= w || y >= h || !mask[y * w + x]) return 0;
    float dc = dist[y * w + x];
    int rr = (int)lroundf(r * 0.5f); if (rr < 1) rr = 1;
    const int rad[2] = { r < 1 ? 1 : r, rr };
    for (int ring = 0; ring < 2; ring++)
        for (int k = 0; k < 8; k++) {
            float a = (float)k * 0.785398163f;
            int sx = x + (int)lroundf(cosf(a) * (float)rad[ring]), sy = y + (int)lroundf(sinf(a) * (float)rad[ring]);
            int in = sx >= 0 && sy >= 0 && sx < w && sy < h;
            int mo = in ? mask[sy * w + sx] : 0;
            float d = in ? dist[sy * w + sx] : TOON_FAR;
            float jump = mo ? fmaxf(TOON_REL_JUMP * dc, TOON_ABS_JUMP) : TOON_ABS_JUMP;
            if (d > dc + jump) return 1;
        }
    return 0;
}
