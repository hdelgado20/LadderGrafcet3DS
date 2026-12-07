/* Ladder y GRAFCET para Nintendo 3DS (puerto del HTML original) */
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXN 16
#define MAXS 16
#define MAXV 192
#define MAGIC 0x4C474633u
#define SAVEF "sdmc:/LadderGrafcet.sav"

typedef struct { int t; char a[12]; int p; } Cell;               /* t: 0 vacio, 1 NO, 2 NC */
typedef struct { int nr; Cell r[3][6]; int ot; char oa[12]; int pt; int on; } Net; /* ot: 0 =, 1 S, 2 R, 3 TON */
typedef struct { char a[64], c[64]; int j; } Stage;
typedef struct { unsigned magic; int nn; Net n[MAXN]; int ns; Stage s[MAXS]; int gi; } Prog;
typedef struct { char n[12]; int v, f, tm; } Var;
typedef struct { char v[12]; int neg, has; char e[64]; } Act;

static Prog G;
static Var vs[MAXV];
static int nv;
static int run, tab, act[MAXS], st[MAXS], gsel;
static struct { int n, r, c; } sel = {0, 0, 0};   /* c==6: salida de la red */
static char lastA[12] = "I0.0";
static int lastP = 1000;
static float oy;

/* ---------- variables ---------- */
static Var *lk(const char *n) { for (int i = 0; i < nv; i++) if (!strcmp(vs[i].n, n)) return &vs[i]; return NULL; }
static Var *fv(const char *n) {
    static Var dummy; Var *v = lk(n);
    if (v) return v;
    if (nv >= MAXV) { dummy.v = 0; return &dummy; }
    v = &vs[nv++]; memset(v, 0, sizeof *v); strncpy(v->n, n, 11); v->f = -1; return v;
}
static int gv(const char *n) { return fv(n)->v; }
static void setv(const char *n, int x) { fv(n)->v = x ? 1 : 0; }
static void ff(void) { for (int i = 0; i < nv; i++) if (vs[i].f >= 0) vs[i].v = vs[i].f; }

/* ---------- expresiones: * & = Y, + | = O, ! = NO, T(ms) ---------- */
static const char *P; static int K;
static int orx(void);
static void sk(void) { while (*P == ' ') P++; }
static int un(void) {
    sk();
    if (*P == '!') { P++; return !un(); }
    if (*P == '(') { P++; int v = orx(); sk(); if (*P == ')') P++; return v; }
    if (*P == 'T' && P[1] == '(') { P += 2; long ms = strtol(P, (char **)&P, 10); sk(); if (*P == ')') P++; return st[K] >= ms; }
    if (*P >= 'A' && *P <= 'Z') {
        char n[12]; int i = 0; n[i++] = *P++;
        while ((isdigit((unsigned char)*P) || *P == '.') && i < 11) n[i++] = *P++;
        n[i] = 0; return gv(n);
    }
    if (*P) P++;
    return 1;
}
static int andx(void) { int a = un(); for (;;) { sk(); if (*P == '&' || *P == '*') { P++; int b = un(); a = a && b; } else break; } return a; }
static int orx(void) { int a = andx(); for (;;) { sk(); if (*P == '|' || *P == '+') { P++; int b = andx(); a = a || b; } else break; } return a; }
static int ev(const char *c, int k) { P = c; K = k; return orx(); }

/* ---------- acciones GRAFCET: "Q0.2", "!Q0.2", "Q0.2=expr" ---------- */
static int isaddr(const char *s) {
    if (!(*s >= 'A' && *s <= 'Z')) return 0; s++;
    if (!isdigit((unsigned char)*s)) return 0;
    while (isdigit((unsigned char)*s)) s++;
    if (*s == '.') { s++; if (!isdigit((unsigned char)*s)) return 0; while (isdigit((unsigned char)*s)) s++; }
    return *s == 0;
}
static int pa(const char *s, Act *o, int mx) {
    char b[64]; int j = 0, n = 0;
    for (; *s && j < 63; s++) if (*s != ' ') b[j++] = *s;
    b[j] = 0;
    char *sp = NULL, *x = strtok_r(b, ",", &sp);
    while (x && n < mx) {
        Act *a = &o[n]; memset(a, 0, sizeof *a);
        char *eq = strchr(x, '=');
        if (eq) { *eq = 0; if (isaddr(x) && eq[1]) { strncpy(a->v, x, 11); strncpy(a->e, eq + 1, 63); a->has = 1; n++; } }
        else if (x[0] == '!' && isaddr(x + 1)) { strncpy(a->v, x + 1, 11); a->neg = 1; n++; }
        else if (isaddr(x)) { strncpy(a->v, x, 11); n++; }
        x = strtok_r(NULL, ",", &sp);
    }
    return n;
}
static int drv(const char *a) {
    Act A[8];
    for (int i = 0; i < G.nn; i++) if (!strcmp(G.n[i].oa, a)) return 1;
    for (int i = 0; i < G.ns; i++) { int m = pa(G.s[i].a, A, 8); for (int k = 0; k < m; k++) if (!strcmp(A[k].v, a)) return 1; }
    return a[0] == 'X' && isdigit((unsigned char)a[1]);
}

/* ---------- simulacion ---------- */
static int val(Cell *e) { return e->t == 1 ? gv(e->a) : e->t == 2 ? !gv(e->a) : 1; }
static void scan(int dt) {
    for (int n = 0; n < G.nn; n++) {
        Net *N = &G.n[n]; int on = 0;
        for (int i = 0; i < N->nr; i++) {
            int p = 1;
            for (int j = 0; j < 6; j++) { Cell *e = &N->r[i][j]; p = p && val(e); e->p = p; }
            on = on || p;
        }
        N->on = on;
        Var *o = fv(N->oa);
        if (N->ot == 0) o->v = on;
        else if (N->ot == 1) { if (on) o->v = 1; }
        else if (N->ot == 2) { if (on) o->v = 0; }
        else { if (on) { o->tm += dt; o->v = o->tm >= N->pt; } else { o->tm = 0; o->v = 0; } }
    }
}
static void gscan(int dt) {
    static Act A[MAXS][8]; int m[MAXS]; int n = G.ns, i, k;
    struct { Var *v; int x; } T[MAXS * 8]; int nt = 0;
    for (i = 0; i < n; i++) m[i] = pa(G.s[i].a, A[i], 8);
    for (i = 0; i < n; i++) if (act[i]) st[i] += dt;
    for (i = 0; i < n; i++)
        if (act[i] && ev(G.s[i].c, i)) {
            int j = G.s[i].j > 0 ? G.s[i].j - 1 : (i + 1) % n;
            if (j >= n) j = 0;
            act[i] = 0; act[j] = 1; st[j] = 0; break;
        }
    for (i = 0; i < n; i++) {
        char xn[12]; sprintf(xn, "X%d", i + 1); setv(xn, act[i]);
        if (act[i]) for (k = 0; k < m[i]; k++) {
            int x = A[i][k].has ? ev(A[i][k].e, i) : !A[i][k].neg;
            T[nt].v = fv(A[i][k].v); T[nt].x = x; nt++;
        }
    }
    for (i = 0; i < n; i++) for (k = 0; k < m[i]; k++) fv(A[i][k].v)->v = 0;
    for (i = 0; i < nt; i++) T[i].v->v = T[i].x ? 1 : 0;
}
static void start(void) {
    for (int i = 0; i < nv; i++) if (vs[i].n[0] != 'I') { vs[i].v = 0; vs[i].tm = 0; }
    for (int i = 0; i < MAXS; i++) { act[i] = (i == G.gi); st[i] = 0; }
}
static void stop(void) {
    for (int i = 0; i < nv; i++) { vs[i].f = -1; if (vs[i].n[0] != 'I') vs[i].v = 0; }
}

/* ---------- programa por defecto / guardado ---------- */
static void def(void) {
    memset(&G, 0, sizeof G); G.magic = MAGIC; G.nn = 3;
    Net *a = &G.n[0]; a->nr = 2;
    a->r[0][0] = (Cell){1, "I0.0", 0}; a->r[0][1] = (Cell){2, "I0.1", 0};
    a->r[1][0] = (Cell){1, "Q0.0", 0}; a->r[1][1] = (Cell){2, "I0.1", 0};
    a->ot = 0; strcpy(a->oa, "Q0.0");
    Net *b = &G.n[1]; b->nr = 1; b->r[0][0] = (Cell){1, "Q0.0", 0}; b->ot = 3; strcpy(b->oa, "T1"); b->pt = 2000;
    Net *c = &G.n[2]; c->nr = 1; c->r[0][0] = (Cell){1, "T1", 0}; c->ot = 0; strcpy(c->oa, "Q0.1");
    G.ns = 3;
    strcpy(G.s[0].c, "I0.2");
    strcpy(G.s[1].a, "Q0.2"); strcpy(G.s[1].c, "T(2000)");
    strcpy(G.s[2].a, "Q0.3"); strcpy(G.s[2].c, "T(1000)");
    G.gi = 0;
}
static void save(void) { FILE *f = fopen(SAVEF, "wb"); if (f) { fwrite(&G, sizeof G, 1, f); fclose(f); } }
static void load(void) {
    FILE *f = fopen(SAVEF, "rb"); int ok = 0;
    if (f) { ok = fread(&G, sizeof G, 1, f) == 1 && G.magic == MAGIC && G.nn >= 1 && G.nn <= MAXN && G.ns >= 1 && G.ns <= MAXS && G.gi >= 0 && G.gi < G.ns; fclose(f); }
    if (!ok) def();
}

/* ---------- direcciones usadas (botones E/S) ---------- */
static char U[3][24][12]; static int nu[3];
static void addu(const char *a) {
    int g = a[0] == 'I' ? 0 : a[0] == 'Q' ? 1 : 2;
    for (int i = 0; i < nu[g]; i++) if (!strcmp(U[g][i], a)) return;
    if (nu[g] < 24) strcpy(U[g][nu[g]++], a);
}
static void scans(const char *s) {
    const char *b = s;
    for (; *s; s++) {
        if ((*s == 'I' || *s == 'Q' || *s == 'M') && (s == b || !isalnum((unsigned char)s[-1]))) {
            const char *p = s + 1; int d1 = 0, d2 = 0;
            while (isdigit((unsigned char)*p)) { p++; d1++; }
            if (d1 && *p == '.') { p++; while (isdigit((unsigned char)*p)) { p++; d2++; } }
            if (d1 && d2 && p - s < 12) { char a[12]; memcpy(a, s, p - s); a[p - s] = 0; addu(a); s = p - 1; }
        }
    }
}
static int key(const char *a) { char *e; long n = strtol(a + 1, &e, 10); return (int)(n * 1000 + atoi(e + 1)); }
static void used(void) {
    nu[0] = nu[1] = nu[2] = 0;
    for (int i = 0; i < G.nn; i++) {
        Net *n = &G.n[i]; scans(n->oa);
        for (int r = 0; r < n->nr; r++) for (int c = 0; c < 6; c++) if (n->r[r][c].t) scans(n->r[r][c].a);
    }
    for (int i = 0; i < G.ns; i++) { scans(G.s[i].a); scans(G.s[i].c); }
    for (int g = 0; g < 3; g++)
        for (int i = 1; i < nu[g]; i++) {
            char t[12]; strcpy(t, U[g][i]); int j = i - 1;
            while (j >= 0 && key(U[g][j]) > key(t)) { strcpy(U[g][j + 1], U[g][j]); j--; }
            strcpy(U[g][j + 1], t);
        }
}

/* ---------- dibujo ---------- */
#define CB C2D_Color32(21, 25, 34, 255)
#define CT C2D_Color32(42, 50, 66, 255)
#define CL C2D_Color32(140, 150, 170, 255)
#define CA C2D_Color32(61, 220, 151, 255)
#define CF C2D_Color32(232, 235, 242, 255)
#define CO C2D_Color32(230, 126, 0, 255)

static C2D_TextBuf tbuf;
static void tx(float x, float y, float s, u32 c, const char *t) {
    C2D_Text d; C2D_TextParse(&d, tbuf, t); C2D_TextOptimize(&d);
    C2D_DrawText(&d, C2D_WithColor, x, y, 0.5f, s, s, c);
}
static void Ln(float a, float b, float c, float d, int on, float w) { u32 k = on ? CA : CL; C2D_DrawLine(a, b, k, c, d, k, w, 0.5f); }
static void Rc(float x, float y, float w, float h, u32 c) {
    C2D_DrawLine(x, y, c, x + w, y, c, 1, 0.5f); C2D_DrawLine(x + w, y, c, x + w, y + h, c, 1, 0.5f);
    C2D_DrawLine(x + w, y + h, c, x, y + h, c, 1, 0.5f); C2D_DrawLine(x, y + h, c, x, y, c, 1, 0.5f);
}

static void dl(void) {
    float ya = 6, selAbs = 0;
    for (int n = 0; n < G.nn; n++) {
        Net *N = &G.n[n]; int nr = N->nr; float hh = nr * 44; int no = run && N->on;
        float y = ya - oy + 14;
        if (sel.n == n) selAbs = ya + 14 + (sel.c < 6 ? sel.r : 0) * 44;
        if (y < 240 && y + hh > 0) {
            char b[24]; sprintf(b, "Red %d", n + 1); tx(4, y - 16, 0.4f, CF, b);
            Ln(24, y, 24, y + hh, 0, 2); Ln(396, y, 396, y + hh, 0, 2);
            for (int r = 0; r < nr; r++) {
                float cy = y + r * 44 + 22;
                for (int c = 0; c < 6; c++) {
                    float x = 24 + c * 50; Cell *e = &N->r[r][c]; int on = run && e->p;
                    Ln(x, cy, x + 50, cy, on, 2);
                    if (e->t) {
                        Ln(x + 18, cy - 9, x + 18, cy + 9, on, 2); Ln(x + 32, cy - 9, x + 32, cy + 9, on, 2);
                        if (e->t == 2) Ln(x + 17, cy + 9, x + 33, cy - 9, on, 1);
                        tx(x + 3, cy - 24, 0.4f, CF, e->a);
                        Var *f = lk(e->a);
                        if (f && f->f >= 0) tx(x + 3, cy + 10, 0.4f, CO, f->f ? "F1" : "F0");
                    }
                    if (sel.n == n && sel.c == c && sel.r == r) Rc(x + 1, cy - 21, 48, 42, CA);
                }
            }
            if (nr > 1) Ln(324, y + 22, 324, y + (nr - 1) * 44 + 22, no, 2);
            float cy = y + 22; u32 k = no ? CA : CL;
            if (N->ot == 3) {
                char b2[24];
                Ln(324, cy, 332, cy, no, 2); Ln(394, cy, 396, cy, no, 2); Rc(332, cy - 18, 62, 36, k);
                sprintf(b2, "TON %s", N->oa); tx(335, cy - 17, 0.38f, CF, b2);
                sprintf(b2, "PT=%d", N->pt); tx(335, cy - 2, 0.38f, CF, b2);
            } else {
                Ln(324, cy, 350, cy, no, 2); Ln(370, cy, 396, cy, no, 2);
                C2D_DrawCircleSolid(360, cy, 0.5f, 10, k); C2D_DrawCircleSolid(360, cy, 0.5f, 8, CB);
                if (N->ot) tx(356, cy - 9, 0.4f, CF, N->ot == 1 ? "S" : "R");
                tx(340, cy - 24, 0.4f, CF, N->oa);
            }
            if (sel.n == n && sel.c == 6) Rc(326, cy - 22, 70, 44, CA);
        }
        ya += 14 + hh + 10;
    }
    if (sel.n >= 0) { oy = selAbs - 90; if (oy < 0) oy = 0; }
}

static void dg(void) {
    int n = G.ns;
    for (int i = 0; i < n; i++) {
        float y = 14 + i * 90 - oy;
        if (y > 240 || y + 90 < 0) continue;
        Stage *g = &G.s[i]; int on = run && act[i];
        int j = g->j > 0 ? g->j : (i + 1) % n + 1;
        float aw = strlen(g->a) * 6 + 12; if (aw < 150) aw = 150; if (aw > 280) aw = 280;
        u32 fg = on ? CB : CF;
        C2D_DrawRectSolid(36, y, 0.5f, 48, 32, on ? CA : CT);
        Rc(36, y, 48, 32, CF);
        if (i == G.gi) Rc(40, y + 4, 40, 24, CF);
        char b[24]; sprintf(b, "%d", i + 1); tx(56, y + 6, 0.5f, fg, b);
        if (g->a[0]) {
            Ln(84, y + 16, 100, y + 16, 0, 1);
            C2D_DrawRectSolid(100, y + 4, 0.5f, aw, 24, on ? CA : CT); Rc(100, y + 4, aw, 24, CF);
            tx(106, y + 8, 0.4f, fg, g->a);
        }
        Ln(60, y + 32, 60, y + 48, 0, 2); Ln(48, y + 48, 72, y + 48, 0, 3);
        tx(80, y + 38, 0.4f, CF, g->c[0] ? g->c : "(sin condicion)");
        if (i < n - 1 && g->j < 1) Ln(60, y + 48, 60, y + 90, 0, 2);
        else { sprintf(b, "-> etapa %d", j); tx(80, y + 54, 0.4f, CF, b); }
        if (i == gsel) Rc(32, y - 4, 56, 40, CA);
    }
    oy = gsel * 90 - 60; if (oy < 0) oy = 0;
}

/* ---------- botones de pantalla tactil ---------- */
enum { B_L = 1, B_G, B_RUN, B_DIR, B_PT, B_NO, B_NC, B_E, B_EQ, B_S, B_R, B_TON, B_PF, B_MF, B_PR, B_MR,
       B_PS, B_MS, B_INI, B_ACC, B_CND, B_JMP, B_IN = 100 };
typedef struct { int x, y, w, h, id, on; char l[16]; } Bt;
static Bt B[64]; static int nb;
static void ab(int col, int row, int id, int on, const char *l) {
    Bt *b = &B[nb++]; b->x = 2 + col * 53; b->y = 4 + row * 30; b->w = 51; b->h = 26; b->id = id; b->on = on;
    strncpy(b->l, l, 15); b->l[15] = 0;
}
static void lay(void) {
    char t[16]; nb = 0;
    ab(0, 0, B_L, tab == 0, "LADDER"); ab(1, 0, B_G, tab == 1, "GRAFCET"); ab(2, 0, B_RUN, run, run ? "STOP" : "RUN");
    if (tab == 0) {
        ab(3, 0, B_DIR, 0, lastA); sprintf(t, "%d", lastP); ab(4, 0, B_PT, 0, t);
        ab(0, 1, B_NO, 0, "NO"); ab(1, 1, B_NC, 0, "NC"); ab(2, 1, B_E, 0, "Vacio"); ab(3, 1, B_EQ, 0, "( )");
        ab(4, 1, B_S, 0, "(S)"); ab(5, 1, B_R, 0, "(R)");
        ab(0, 2, B_TON, 0, "TON"); ab(1, 2, B_PF, 0, "+Fila"); ab(2, 2, B_MF, 0, "-Fila");
        ab(3, 2, B_PR, 0, "+Red"); ab(4, 2, B_MR, 0, "-Red");
    } else {
        ab(3, 0, B_ACC, 0, "Accion"); ab(4, 0, B_CND, 0, "Cond."); ab(5, 0, B_JMP, 0, "Salto");
        ab(0, 1, B_PS, 0, "+Etapa"); ab(1, 1, B_MS, 0, "-Etapa"); ab(2, 1, B_INI, 0, "Inicial");
    }
    for (int i = 0; i < nu[0] && i < 12; i++) {
        Bt *b = &B[nb++]; b->x = 2 + (i % 6) * 53; b->y = 98 + (i / 6) * 30; b->w = 51; b->h = 26;
        b->id = B_IN + i; b->on = gv(U[0][i]); strcpy(b->l, U[0][i]);
    }
}
static void drawBottom(void) {
    for (int i = 0; i < nb; i++) {
        Bt *b = &B[i]; u32 fg = b->on ? CB : CF;
        C2D_DrawRectSolid(b->x, b->y, 0.5f, b->w, b->h, b->on ? CA : CT);
        if (b->id >= B_IN) { Var *f = lk(b->l); if (f && f->f >= 0) Rc(b->x, b->y, b->w, b->h, CO); }
        tx(b->x + 4, b->y + 5, 0.4f, fg, b->l);
    }
    int k = 0;
    for (int g = 1; g < 3; g++)
        for (int i = 0; i < nu[g] && k < 18; i++, k++) {
            int x = 2 + (k % 6) * 53, y = 162 + (k / 6) * 24, on = gv(U[g][i]);
            C2D_DrawRectSolid(x, y, 0.5f, 51, 20, on ? CA : CT);
            tx(x + 4, y + 3, 0.4f, on ? CB : CF, U[g][i]);
        }
    tx(4, 232 - 8, 0.33f, CL, "D-pad: mover   L/R: Ladder/GRAFCET   A (RUN): forzar   START: salir");
}

/* ---------- teclado ---------- */
static int kbd(const char *hint, char *buf, int n, int num) {
    SwkbdState s; char o[80] = {0};
    swkbdInit(&s, num ? SWKBD_TYPE_NUMPAD : SWKBD_TYPE_NORMAL, 2, n - 1);
    swkbdSetHintText(&s, hint); swkbdSetInitialText(&s, buf); swkbdSetValidation(&s, SWKBD_ANYTHING, 0, 0);
    if (swkbdInputText(&s, o, sizeof o) == SWKBD_BUTTON_CONFIRM) {
        for (char *p = o; *p; p++) *p = toupper((unsigned char)*p);
        strncpy(buf, o, n - 1); buf[n - 1] = 0; return 1;
    }
    return 0;
}
static Cell *selcell(void) { return sel.c < 6 ? &G.n[sel.n].r[sel.r][sel.c] : NULL; }
static void pickAddr(void) {
    Cell *c = selcell();
    if (c) { if (c->t) strcpy(lastA, c->a); }
    else { strcpy(lastA, G.n[sel.n].oa); lastP = G.n[sel.n].pt; }
}

static void press(int id) {
    if (id == B_L) { tab = 0; return; }
    if (id == B_G) { tab = 1; return; }
    if (id == B_RUN) { run = !run; if (run) { save(); start(); } else stop(); return; }
    if (id >= B_IN) { int i = id - B_IN; if (i < nu[0]) { Var *v = fv(U[0][i]); v->v = !v->v; } return; }
    if (run) return;
    Net *N = &G.n[sel.n]; Cell *c = selcell(); char t[64];
    switch (id) {
    case B_DIR: strcpy(t, lastA);
        if (kbd("Direccion (I0.0, Q0.1, M0.0, T1)", t, 12, 0)) {
            strcpy(lastA, t);
            if (c) { if (c->t) strcpy(c->a, t); } else strcpy(N->oa, t);
        } break;
    case B_PT: sprintf(t, "%d", lastP);
        if (kbd("PT en ms", t, 12, 1)) { lastP = atoi(t); if (!c) N->pt = lastP; } break;
    case B_NO: case B_NC: if (c) { c->t = id == B_NO ? 1 : 2; strcpy(c->a, lastA); } break;
    case B_E: if (c) { memset(c, 0, sizeof *c); } break;
    case B_EQ: case B_S: case B_R: case B_TON:
        N->ot = id == B_EQ ? 0 : id == B_S ? 1 : id == B_R ? 2 : 3; strcpy(N->oa, lastA); N->pt = lastP; break;
    case B_PF: if (N->nr < 3) { memset(N->r[N->nr], 0, sizeof N->r[0]); N->nr++; } break;
    case B_MF: if (N->nr > 1) { N->nr--; if (sel.r >= N->nr) sel.r = N->nr - 1; } break;
    case B_PR: if (G.nn < MAXN) { Net *z = &G.n[G.nn]; memset(z, 0, sizeof *z); z->nr = 1; strcpy(z->oa, "Q0.0"); sel.n = G.nn++; sel.r = 0; sel.c = 0; } break;
    case B_MR: if (G.nn > 1) {
            for (int i = sel.n; i < G.nn - 1; i++) G.n[i] = G.n[i + 1];
            G.nn--; if (sel.n >= G.nn) sel.n = G.nn - 1; sel.r = 0; } break;
    case B_PS: if (G.ns < MAXS) { memset(&G.s[G.ns], 0, sizeof(Stage)); gsel = G.ns++; } break;
    case B_MS: if (G.ns > 1) {
            for (int i = gsel; i < G.ns - 1; i++) G.s[i] = G.s[i + 1];
            G.ns--; gsel = 0; if (G.gi >= G.ns) G.gi = 0; } break;
    case B_INI: G.gi = gsel; break;
    case B_ACC: strcpy(t, G.s[gsel].a); if (kbd("Accion: Q0.2, !Q0.3, Q0.4=I0.0*I0.1", t, 64, 0)) strcpy(G.s[gsel].a, t); break;
    case B_CND: strcpy(t, G.s[gsel].c); if (kbd("Cond.: I0.0*!I0.1+T(2000)", t, 64, 0)) strcpy(G.s[gsel].c, t); break;
    case B_JMP: sprintf(t, "%d", G.s[gsel].j);
        if (kbd("Salto a etapa (0 = siguiente)", t, 12, 1)) { int v = atoi(t); if (v < 0) v = 0; if (v > G.ns) v = G.ns; G.s[gsel].j = v; } break;
    }
}

int main(void) {
    gfxInitDefault(); C3D_Init(C3D_DEFAULT_CMDBUF_SIZE); C2D_Init(8192); C2D_Prepare();
    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(8192);
    load(); used();
    u64 last = osGetTime(); int acc = 0;

    while (aptMainLoop()) {
        hidScanInput();
        u32 kd = hidKeysDown();
        if (kd & KEY_START) break;
        used(); lay();

        if (kd & KEY_TOUCH) {
            touchPosition tp; hidTouchRead(&tp);
            for (int i = 0; i < nb; i++)
                if (tp.px >= B[i].x && tp.px < B[i].x + B[i].w && tp.py >= B[i].y && tp.py < B[i].y + B[i].h) { press(B[i].id); break; }
        }
        if (kd & KEY_L) tab = 0;
        if (kd & KEY_R) tab = 1;
        if (tab == 0) {
            int mv = 0;
            if (kd & KEY_DRIGHT) { if (sel.c < 6) sel.c++; mv = 1; }
            if (kd & KEY_DLEFT) { if (sel.c > 0) sel.c--; mv = 1; }
            if (kd & KEY_DUP) { if (sel.r > 0) sel.r--; else if (sel.n > 0) { sel.n--; sel.r = G.n[sel.n].nr - 1; } mv = 1; }
            if (kd & KEY_DDOWN) { if (sel.r < G.n[sel.n].nr - 1) sel.r++; else if (sel.n < G.nn - 1) { sel.n++; sel.r = 0; } mv = 1; }
            if (sel.n >= G.nn) sel.n = G.nn - 1;
            if (sel.r >= G.n[sel.n].nr) sel.r = G.n[sel.n].nr - 1;
            if (mv && !run) pickAddr();
            if (run && (kd & KEY_A)) {
                Cell *c = selcell();
                if (c && c->t && !drv(c->a)) { Var *v = fv(c->a); v->f = v->f < 0 ? 1 : v->f == 1 ? 0 : -1; ff(); }
            }
        } else {
            if ((kd & KEY_DUP) && gsel > 0) gsel--;
            if ((kd & KEY_DDOWN) && gsel < G.ns - 1) gsel++;
        }
        if (gsel >= G.ns) gsel = G.ns - 1;

        u64 now = osGetTime(); acc += (int)(now - last); last = now; if (acc > 500) acc = 500;
        if (run) { while (acc >= 100) { ff(); scan(100); gscan(100); ff(); acc -= 100; } } else acc = 0;

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(tbuf);
        C2D_TargetClear(top, CB); C2D_SceneBegin(top);
        if (tab == 0) dl(); else dg();
        tx(350, 1, 0.45f, run ? CA : CL, run ? "RUN" : "STOP");
        C2D_TargetClear(bot, CB); C2D_SceneBegin(bot);
        drawBottom();
        C3D_FrameEnd(0);
    }
    save();
    C2D_TextBufDelete(tbuf); C2D_Fini(); C3D_Fini(); gfxExit();
    return 0;
}
