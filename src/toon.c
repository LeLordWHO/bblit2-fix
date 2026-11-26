// Contorno de desenho animado: separação dos triângulos e regra da borda (ver toon.h)
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "toon.h"
#include "interp.h"

int toon_is_object(int cls) { return cls >= TOON_CLS_MESH2 && cls <= TOON_CLS_MESH4; }

static int keep_cls(int cls) { return cls == TOON_CLS_BLOCK || toon_is_object(cls); }

int toon_collect(const GR_CMD *cmd, int n, const TOON_SRC *src, TOON_TRI *out, int cap) {
    int got = 0, blend = 0, atest = 0, tex2d = 0, mode = 0, vp = -1, ortho = -1, tci = -1, nv = 0;
    unsigned tex = 0, bdst = 0;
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
        case GR_BLENDFUNC: bdst = c->u[1]; break;
        case GR_CLEAR: if (c->u[0] == 0x0100) return got; break;   // glClear só da profundidade: depois vem o HUD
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
            if (ok && !(blend && (low_alpha || bdst == 1 /* GL_ONE: aditivo */))) {
                t.tex = tex2d ? tex : 0; t.obj = (unsigned char)all_obj; t.cut = (unsigned char)(atest || blend); t.vp = vp; t.ortho = ortho;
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

int toon_edge_ref(const unsigned char *mask, const float *dist, int w, int h, int x, int y, int r, const int rect[4]) {
    if (x < 0 || y < 0 || x >= w || y >= h || !mask[y * w + x]) return 0;
    int x0 = 0, y0 = 0, x1 = w, y1 = h;
    if (rect) { x0 = rect[0] > 0 ? rect[0] : 0; y0 = rect[1] > 0 ? rect[1] : 0; x1 = rect[2] < w ? rect[2] : w; y1 = rect[3] < h ? rect[3] : h; }
    float dc = dist[y * w + x];
    int rr = (int)lroundf(r * 0.5f); if (rr < 1) rr = 1;
    const int rad[2] = { r < 1 ? 1 : r, rr };
    for (int ring = 0; ring < 2; ring++)
        for (int k = 0; k < 8; k++) {
            float a = (float)k * 0.785398163f;
            int sx = x + (int)lroundf(cosf(a) * (float)rad[ring]), sy = y + (int)lroundf(sinf(a) * (float)rad[ring]);
            if (sx < x0 || sy < y0 || sx >= x1 || sy >= y1) continue;   // fora da viewport: não conta
            int mo = mask[sy * w + sx];
            float d = dist[sy * w + sx];
            float jump = mo ? fmaxf(TOON_REL_JUMP * dc, TOON_ABS_JUMP) : TOON_ABS_JUMP;
            if (d > dc + jump) return 1;
        }
    return 0;
}

// ---------------------------------------------------------------- volume (etapa A4)
void toon_view(float X, float Y, float z, float K, float out[3]) {
    double D = ip_div(z);
    out[0] = (float)(X * D / K); out[1] = (float)(Y * D / K); out[2] = z;
}

static int pow2_at_least(int v) { int p = 1; while (p < v && p < (1 << 26)) p <<= 1; return p; }

void toon_nwork_free(TOON_NWORK *w) {
    free(w->pkey); free(w->pgen); free(w->pacc); free(w->ekey); free(w->egen); free(w->eref);
    free(w->tpt); free(w->tcmd); free(w->tadj); free(w->tn); free(w->tc); free(w->tcomp); free(w->queue);
    free(w->tflip);
    memset(w, 0, sizeof *w);
}

int toon_nwork_init(TOON_NWORK *w, int points, int tris) {
    memset(w, 0, sizeof *w);
    w->pcap = pow2_at_least(points < 1 ? 1 : points);
    w->tcap = tris < 1 ? 1 : tris;
    w->ecap = pow2_at_least(w->tcap * 6);
    size_t P = (size_t)w->pcap, E = (size_t)w->ecap, T = (size_t)w->tcap;
    w->pkey = calloc(P * 3, sizeof *w->pkey); w->pgen = calloc(P, sizeof *w->pgen); w->pacc = calloc(P * 4, sizeof *w->pacc);
    w->ekey = calloc(E * 2, sizeof *w->ekey); w->egen = calloc(E, sizeof *w->egen); w->eref = calloc(E * 2, sizeof *w->eref);
    w->tpt = calloc(T * 3, sizeof *w->tpt); w->tcmd = calloc(T * 3, sizeof *w->tcmd); w->tadj = calloc(T * 3, sizeof *w->tadj);
    w->tn = calloc(T * 3, sizeof *w->tn); w->tc = calloc(T * 3, sizeof *w->tc);
    w->tcomp = calloc(T, sizeof *w->tcomp); w->queue = calloc(T, sizeof *w->queue); w->tflip = calloc(T, sizeof *w->tflip);
    if (!w->pkey || !w->pgen || !w->pacc || !w->ekey || !w->egen || !w->eref || !w->tpt || !w->tcmd || !w->tadj || !w->tn ||
        !w->tc || !w->tcomp || !w->queue || !w->tflip) { toon_nwork_free(w); return 0; }
    return 1;
}

static unsigned mix3(unsigned a, unsigned b, unsigned c) {
    unsigned h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;
    return h ^ h >> 15;
}
// ponto do pool (u[0..2]) no mapa: índice, ou -1 se lotou (no máximo 3/4 do mapa, para a busca continuar curta)
static int point_slot(TOON_NWORK *w, const unsigned u[3]) {
    unsigned m = (unsigned)w->pcap - 1, s = mix3(u[0], u[1], u[2]) & m;
    for (int k = 0; k < w->pcap; k++, s = (s + 1) & m) {
        unsigned *key = &w->pkey[s * 3];
        if (w->pgen[s] != w->gen) {
            if (w->pused >= w->pcap / 4 * 3) return -1;
            w->pused++; w->pgen[s] = w->gen; key[0] = u[0]; key[1] = u[1]; key[2] = u[2];
            w->pacc[s * 4] = w->pacc[s * 4 + 1] = w->pacc[s * 4 + 2] = w->pacc[s * 4 + 3] = 0;
            return (int)s;
        }
        if (key[0] == u[0] && key[1] == u[1] && key[2] == u[2]) return (int)s;
    }
    return -1;
}
// aresta (lo, hi) no mapa: índice, *fresh = 1 se acabou de entrar; -1 se lotou
static int edge_slot(TOON_NWORK *w, unsigned lo, unsigned hi, int *fresh) {
    unsigned m = (unsigned)w->ecap - 1, s = mix3(lo, hi, 0x51ED) & m;
    for (int k = 0; k < w->ecap; k++, s = (s + 1) & m) {
        if (w->egen[s] != w->gen) { w->egen[s] = w->gen; w->ekey[s * 2] = lo; w->ekey[s * 2 + 1] = hi; *fresh = 1; return (int)s; }
        if (w->ekey[s * 2] == lo && w->ekey[s * 2 + 1] == hi) { *fresh = 0; return (int)s; }
    }
    return -1;
}

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

int toon_normals(const GR_CMD *cmd, int n, const TOON_SRC *src, float K, float (*nrm)[3], TOON_NWORK *w) {
    for (int i = 0; i < n; i++) nrm[i][0] = nrm[i][1] = nrm[i][2] = 0;
    if (!w || !w->tpt || !(K > 0)) return 0;
    if (++w->gen == 0) {   // a geração deu a volta: limpa as marcas
        memset(w->pgen, 0, sizeof *w->pgen * (size_t)w->pcap); memset(w->egen, 0, sizeof *w->egen * (size_t)w->ecap); w->gen = 1;
    }
    w->pused = 0;
    // 1. triângulos de objeto, no espaço de vista
    int nt = 0, blend = 0, mode = 0, nv = 0, ok = 1, low = 0, ci[3] = { 0, 0, 0 };
    unsigned bdst = 0; float alpha = 1, v[3][3];
    for (int i = 0; i < n && nt < w->tcap; i++) {
        const GR_CMD *c = &cmd[i];
        unsigned op = c->op & ~(unsigned)GR_RAW;
        if (op == GR_ENABLE || op == GR_DISABLE) { if (c->u[0] == 0x0BE2) blend = op == GR_ENABLE; }
        else if (op == GR_BLENDFUNC) bdst = c->u[1];
        else if (op == GR_CLEAR) { if (c->u[0] == 0x0100) break; }   // glClear só da profundidade: depois vem o HUD
        else if (op == GR_COLOR) alpha = (float)c->d[3];
        else if (op == GR_BEGIN) { mode = (int)c->u[0]; nv = 0; ok = 1; low = 0; }
        else if (op == GR_END) mode = 0;
        else if (op == GR_VERTEX && mode == 4) {
            float p[3] = { (float)c->d[0], (float)c->d[1], (float)c->d[2] };
            if (!toon_is_object((int)c->d[4]) || c->d[2] == 0) ok = 0;
            if (alpha < TOON_SOLID_ALPHA) low = 1;
            if (src && src->pos) src->pos(src->u, i, p);
            if (p[2] > -2) ok = 0;                        // atrás da câmera ou colado nela
            ci[nv] = i; toon_view(p[0], p[1], p[2], K, v[nv]);
            if (++nv < 3) continue;
            nv = 0;
            if (ok && !(blend && (low || bdst == 1 /* GL_ONE: aditivo */))) {
                int pt[3];
                for (int k = 0; k < 3; k++) pt[k] = point_slot(w, cmd[ci[k]].u);
                if (pt[0] >= 0 && pt[1] >= 0 && pt[2] >= 0) {
                    float a[3] = { v[1][0] - v[0][0], v[1][1] - v[0][1], v[1][2] - v[0][2] };
                    float b[3] = { v[2][0] - v[0][0], v[2][1] - v[0][1], v[2][2] - v[0][2] };
                    float *N = &w->tn[nt * 3], *C = &w->tc[nt * 3];
                    N[0] = a[1] * b[2] - a[2] * b[1]; N[1] = a[2] * b[0] - a[0] * b[2]; N[2] = a[0] * b[1] - a[1] * b[0];
                    for (int k = 0; k < 3; k++) {
                        C[k] = (v[0][k] + v[1][k] + v[2][k]) / 3;
                        w->tpt[nt * 3 + k] = pt[k]; w->tcmd[nt * 3 + k] = ci[k];
                    }
                    nt++;
                }
            }
            ok = 1; low = 0;
        }
    }
    // 2. vizinhas pelas arestas comuns (as duas primeiras faces de cada aresta)
    for (int f = 0; f < nt; f++)
        for (int e = 0; e < 3; e++) {
            int a = w->tpt[f * 3 + e], b = w->tpt[f * 3 + (e + 1) % 3], fresh;
            w->tadj[f * 3 + e] = -1;
            if (a == b) continue;
            int dir = a < b, s = edge_slot(w, (unsigned)(a < b ? a : b), (unsigned)(a < b ? b : a), &fresh);
            if (s < 0) continue;
            int *r = &w->eref[s * 2];
            if (fresh) { r[0] = f * 3 + e; r[1] = dir << 8 | 1; continue; }
            int cnt = r[1] & 0xff;
            if (cnt == 1 && r[0] / 3 != f) {
                int rel = (r[1] >> 8) == dir;                 // mesmo sentido: as duas faces discordam
                w->tadj[r[0]] = f * 2 + rel; w->tadj[f * 3 + e] = r[0] / 3 * 2 + rel;
            }
            if (cnt < 255) r[1]++;
        }
    // 3. peças: busca em largura pondo as faces no mesmo sentido
    for (int f = 0; f < nt; f++) w->tcomp[f] = -1;
    int nc = 0;
    for (int f0 = 0; f0 < nt; f0++) {
        if (w->tcomp[f0] >= 0) continue;
        int head = 0, tail = 0;
        w->tcomp[f0] = nc; w->tflip[f0] = 0; w->queue[tail++] = f0;
        while (head < tail) {
            int x = w->queue[head++];
            for (int e = 0; e < 3; e++) {
                int r = w->tadj[x * 3 + e];
                if (r < 0 || w->tcomp[r >> 1] >= 0) continue;
                w->tcomp[r >> 1] = nc; w->tflip[r >> 1] = (unsigned char)(w->tflip[x] ^ (r & 1)); w->queue[tail++] = r >> 1;
            }
        }
        nc++;
    }
    // 4. soma por ponto das normais das faces, todas no sentido da peça, com peso de área: a média não depende da
    // câmera, e o ponto do contorno fica com a normal de lado
    for (int f = 0; f < nt; f++) {
        const float *N = &w->tn[f * 3];
        float sg = w->tflip[f] ? -1.0f : 1.0f, wt = sqrtf(dot3(N, N));
        for (int k = 0; k < 3; k++) {
            float *acc = &w->pacc[w->tpt[f * 3 + k] * 4];
            acc[0] += sg * N[0]; acc[1] += sg * N[1]; acc[2] += sg * N[2]; acc[3] += wt;
        }
    }
    // 5. normal de cada canto: a média do ponto, do lado da face que a câmera vê (peça fechada: o lado de fora nas
    // faces da frente; peça aberta vista por dentro: o lado de dentro). Não há escolha por peça que possa trocar de
    // um quadro para o outro.
    int got = 0;
    for (int f = 0; f < nt; f++) {
        const float *N = &w->tn[f * 3], *C = &w->tc[f * 3];
        float sg = w->tflip[f] ? -1.0f : 1.0f, facing = -sg * dot3(N, C);   // face no sentido da peça · direção da câmera
        float side = facing < 0 ? -1.0f : 1.0f;
        for (int k = 0; k < 3; k++) {
            const float *acc = &w->pacc[w->tpt[f * 3 + k] * 4];
            float l = sqrtf(dot3(acc, acc));
            if (!(acc[3] > 0) || !(l > 1e-4f * acc[3])) continue;   // média anulada ou sem área: cor original
            float *o = nrm[w->tcmd[f * 3 + k]];
            o[0] = side * acc[0] / l; o[1] = side * acc[1] / l; o[2] = side * acc[2] / l;
            got++;
        }
    }
    return got;
}

const float toon_light_front[3] = { -0.352206f, 0.553467f, 0.754727f };   // (-0.35, 0.55, 0.75) normalizado
const float toon_light_side[3] = { -0.609208f, 0.609208f, 0.507673f };    // (-0.6, 0.6, 0.5) normalizado

void toon_shade(const float c[3], const float n[3], const float v[3], const float L[3], float volume, float rim, float out[3]) {
    float meio = 0.5f + 0.5f * dot3(n, L), s = 1 - volume * 0.7f * (1 - meio);
    float nv = dot3(n, v); nv = nv < 0 ? 0 : nv > 1 ? 1 : nv;
    float t = (0.6f - meio) / 0.2f; t = t < 0 ? 0 : t > 1 ? 1 : t;   // lado da sombra: 1 com meio <= 0.4, 0 com meio >= 0.6
    float b = rim * (1 - nv) * (1 - nv) * (1 - nv) * t * t * (3 - 2 * t);
    for (int k = 0; k < 3; k++) {
        float x = c[k] * s, y = x + (1 - x) * b * 0.5f;
        out[k] = y < 0 ? 0 : y > 1 ? 1 : y;
    }
}

// ---------------------------------------------------------------- sombras de contato (etapa A5)
void toon_cam_view(const TOON_CAM *c, float fx, float fy, float depth01, float out[3]) {
    float D = depth01 * c->zfar;
    float sx = c->l + (fx - c->vx) / c->vw * (c->r - c->l), sy = c->b + (fy - c->vy) / c->vh * (c->t - c->b);
    out[0] = sx * D / c->K; out[1] = sy * D / c->K; out[2] = -D;
}

float toon_ao_radius_px(const TOON_CAM *c, float R, float D) {
    float r = D > 0 ? R * c->K / D * (c->vw / (c->r - c->l)) : 48;
    return r < 1.5f ? 1.5f : r > 48 ? 48 : r;
}

#define TOON_SKY01 0.9999f
static int ao_inside(const TOON_CAM *c, int w, int h, int x, int y) {
    return x >= 0 && y >= 0 && x < w && y < h && x >= c->vx && y >= c->vy && x < c->vx + c->vw && y < c->vy + c->vh;
}
// tangente no eixo (dx, dy): o vizinho válido com a profundidade mais parecida, sempre no sentido +eixo; 0 = nenhum
static int ao_tangent(const float *d, int w, int h, int x, int y, int dx, int dy, const TOON_CAM *c, const float P[3], float t[3]) {
    float dc = d[y * w + x], best = 2; int got = 0;
    for (int s = 1; s >= -1; s -= 2) {
        int qx = x + s * dx, qy = y + s * dy;
        if (!ao_inside(c, w, h, qx, qy)) continue;
        float dq = d[qy * w + qx];
        if (dq >= TOON_SKY01 || fabsf(dq - dc) >= best) continue;
        float Q[3]; toon_cam_view(c, qx + 0.5f, qy + 0.5f, dq, Q);
        for (int k = 0; k < 3; k++) t[k] = (Q[k] - P[k]) * (float)s;
        best = fabsf(dq - dc); got = 1;
    }
    return got;
}

#define AO_BIAS 0.766f   // sen 50°: dobras de até ~45° do terreno não escurecem
#define AO_GAIN 2.2f   // o canto de parede e o contato sob os personagens com a mesma força de antes
float toon_ao_ref(const float *depth01, int w, int h, int x, int y, const TOON_CAM *c, float R, int rot) {
    if (!ao_inside(c, w, h, x, y)) return 0;
    float dc = depth01[y * w + x];
    if (dc >= TOON_SKY01) return 0;
    float P[3], tx[3], ty[3], n[3];
    toon_cam_view(c, x + 0.5f, y + 0.5f, dc, P);
    if (!ao_tangent(depth01, w, h, x, y, 1, 0, c, P, tx) || !ao_tangent(depth01, w, h, x, y, 0, 1, c, P, ty)) return 0;
    n[0] = tx[1] * ty[2] - tx[2] * ty[1]; n[1] = tx[2] * ty[0] - tx[0] * ty[2]; n[2] = tx[0] * ty[1] - tx[1] * ty[0];
    float ln = sqrtf(dot3(n, n));
    if (!(ln > 0)) return 0;
    float side = dot3(n, P) > 0 ? -1.0f : 1.0f;            // para a câmera: dot(n, -P) > 0
    for (int k = 0; k < 3; k++) n[k] *= side / ln;
    float rpx = toon_ao_radius_px(c, R, -P[2]), sum = 0;
    for (int i = 0; i < 12; i++) {
        float a = (i + 0.5f) / 12, ang = a * 3 * 6.2831853f + (float)rot * 0.39269908f;
        int qx = (int)floorf(x + 0.5f + cosf(ang) * a * rpx), qy = (int)floorf(y + 0.5f + sinf(ang) * a * rpx);
        if (!ao_inside(c, w, h, qx, qy)) continue;
        float dq = depth01[qy * w + qx];
        if (dq >= TOON_SKY01) continue;
        float Q[3], v[3];
        toon_cam_view(c, qx + 0.5f, qy + 0.5f, dq, Q);
        for (int k = 0; k < 3; k++) v[k] = Q[k] - P[k];
        float L = sqrtf(dot3(v, v));
        if (L > R || L < 1e-6f) continue;
        float cs = (dot3(v, n) / L - AO_BIAS) / (1 - AO_BIAS) * AO_GAIN;   // dobras do terreno não escurecem
        if (cs > 0) sum += cs * (1 - (L / R) * (L / R));
    }
    float occ = 1.5f * 2 * sum / 12;
    return occ > 1 ? 1 : occ;
}

static int cross_cam(const float tx[3], const float ty[3], const float P[3], float n[3]) {   // normal virada para a câmera
    n[0] = tx[1] * ty[2] - tx[2] * ty[1]; n[1] = tx[2] * ty[0] - tx[0] * ty[2]; n[2] = tx[0] * ty[1] - tx[1] * ty[0];
    float ln = sqrtf(dot3(n, n));
    if (!(ln > 0)) return 0;
    float side = dot3(n, P) > 0 ? -1.0f : 1.0f;
    for (int k = 0; k < 3; k++) n[k] *= side / ln;
    return 1;
}
static int local_normal(const float *d, int w, int h, int x, int y, const TOON_CAM *c, float P[3], float n[3], float tx[3], float ty[3]) {
    float dc = d[y * w + x];
    if (dc >= TOON_SKY01) return 0;
    toon_cam_view(c, x + 0.5f, y + 0.5f, dc, P);
    return ao_tangent(d, w, h, x, y, 1, 0, c, P, tx) && ao_tangent(d, w, h, x, y, 0, 1, c, P, ty) && cross_cam(tx, ty, P, n);
}
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
// tangente larga no eixo (dx, dy): pontos a ±s e ±s/2 pixels pesados pela superfície deles (normal a até 45° da local
// conta inteira, some até 50°: dobra do terreno conta, parede e canto de 90° nunca, a qualquer distância, então a normal
// não entorta perto deles) e pela corda até eles (até 45° do plano local, some até 60°: degrau de objeto baixo). Soma
// das direções unitárias das cordas (sentido +eixo); o peso que faltar vem da tangente local tl
static void sun_tangent(const float *d, int w, int h, int x, int y, int dx, int dy, int s, const TOON_CAM *c,
                        const float P[3], const float nl[3], const float tl[3], float t[3]) {
    float acc[3] = { 0, 0, 0 }, W = 0;
    for (int k = 0; k < 4; k++) {
        int sg = k & 1 ? -1 : 1, r = k < 2 ? s : (s + 1) / 2, qx = x + sg * r * dx, qy = y + sg * r * dy;
        if (!ao_inside(c, w, h, qx, qy)) continue;
        float Q[3], nq[3], a[3], b[3];
        if (!local_normal(d, w, h, qx, qy, c, Q, nq, a, b)) continue;
        float v[3] = { (Q[0] - P[0]) * sg, (Q[1] - P[1]) * sg, (Q[2] - P[2]) * sg }, lv = sqrtf(dot3(v, v));
        if (!(lv > 0)) continue;
        float wn = clamp01((dot3(nq, nl) - 0.6428f) / 0.0643f);           // cos 50° .. cos 45°
        float wc = clamp01((0.8660f - fabsf(dot3(v, nl)) / lv) / 0.1589f);   // sen 60° .. sen 45°
        float wk = wn * wc;
        for (int j = 0; j < 3; j++) acc[j] += wk * v[j] / lv;
        W += wk;
    }
    float lt = sqrtf(dot3(tl, tl)), la = sqrtf(dot3(acc, acc)), m = W < 1 ? W : 1;
    for (int j = 0; j < 3; j++) t[j] = (la > 0 ? acc[j] / la * m : 0) + (lt > 0 ? tl[j] / lt : 0) * (1 - m);
}
int toon_sun_normal(const float *depth01, int w, int h, int x, int y, const TOON_CAM *c, float Rs, float out[3]) {
    if (!ao_inside(c, w, h, x, y)) return 0;
    float P[3], tx[3], ty[3], nl[3], wx[3], wy[3];
    if (!local_normal(depth01, w, h, x, y, c, P, nl, tx, ty)) return 0;
    float D = -P[2], r = D > 0 ? Rs * c->K / D * (c->vw / (c->r - c->l)) : 48;
    int s = r < 1 ? 1 : r > 48 ? 48 : (int)(r + 0.5f);
    sun_tangent(depth01, w, h, x, y, 1, 0, s, c, P, nl, tx, wx);
    sun_tangent(depth01, w, h, x, y, 0, 1, s, c, P, nl, ty, wy);
    if (!cross_cam(wx, wy, P, out)) memcpy(out, nl, sizeof nl);
    return 1;
}

// ---------------------------------------------------------------- luz da cena (0.15, etapa 2)
static float sun_meio(float meio, float sun) { return 1 + sun * 0.7f * (meio - 0.75f); }   // 0,75: a face média não muda
float toon_sun_factor(const float n[3], const float L[3], float sun) { return sun_meio(0.5f + 0.5f * dot3(n, L), sun); }

void toon_bounce_chroma(const float acc[3], float ws, int n, const float self[3], float out[3]) {
    float sum = acc[0] + acc[1] + acc[2], amt = n > 0 ? 12 * ws / n : 0;   // um peso inteiro em 12 amostras já dá a cor toda
    if (amt > 1) amt = 1;
    for (int k = 0; k < 3; k++) out[k] = 1 / 3.f;
    if (!(ws > 0) || !(sum > 1e-4f) || !(amt > 0)) return;
    // quem recebe já tem a cor que vem (grama na dobra da grama): a parte que falta é a distância até ela, em
    // proporção à distância até o neutro (cinza recebe tudo; madeira, bem diferente da grama, também)
    float ss = self ? self[0] + self[1] + self[2] : 0, dn = 0, dsf = 0;
    for (int k = 0; k < 3; k++) {
        float c = acc[k] / sum, e = c - 1 / 3.f, f = ss > 1e-4f ? c - self[k] / ss : e;
        dn += e * e; dsf += f * f;
    }
    float d = dn > 1e-12f ? sqrtf(dsf / dn) : 0;
    if (d > 1) d = 1;
    for (int k = 0; k < 3; k++) out[k] = 1 / 3.f + (acc[k] / sum - 1 / 3.f) * amt * d;
}

void toon_light_factor(float occ, float meio, const float chroma[3], int obj, float contact, float sun, float bounce, float out[3]) {
    float f = (obj ? 1 : sun_meio(meio, sun)) * (1 - contact * occ);
    for (int k = 0; k < 3; k++) {
        float b = 1 + (3 * chroma[k] - 1) * bounce, v = f * b;
        out[k] = v < 0 ? 0 : v > 2 ? 2 : v;
    }
}
