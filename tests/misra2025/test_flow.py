import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from tools.ci.misra_flow import CHECKS, directives, lexical_extra, scan


def check_text(source):
    hits = set()
    for check in (directives, lexical_extra):
        check(source, lambda rule, line: hits.add(rule))
    return hits


def check_ast(source):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / 'test.c').write_text(source)
        proc = subprocess.run(['clang', '-std=c11', '-Wno-everything', '-fsyntax-only',
                               '-Xclang', '-ast-dump=json', 'test.c'],
                              cwd=root, capture_output=True, timeout=60, text=True)
        if proc.returncode:
            raise AssertionError(proc.stderr)
        hits = set()
        scan(json.loads(proc.stdout), Path('test.c'), root, (), lambda r, f, n: hits.add(r))
        return hits


HEADER = """
typedef struct { int dummy; } FILE;
typedef unsigned long size_t;
typedef int thrd_t;
typedef int mtx_t;
typedef int tss_t;
typedef int cnd_t;
enum { mtx_plain, mtx_timed };
int mtx_init(mtx_t *, int);
int mtx_lock(mtx_t *);
int mtx_unlock(mtx_t *);
int mtx_timedlock(mtx_t *, void *);
void mtx_destroy(mtx_t *);
void tss_delete(tss_t);
void *tss_get(tss_t);
int thrd_detach(thrd_t);
int cnd_wait(cnd_t *, mtx_t *);
long strtol(const char *, char **, int);
void *malloc(size_t);
void free(void *);
char *getenv(const char *);
int isspace(int);
void *memcpy(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);
char *strcpy(char *, const char *);
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int fputc(int, FILE *);
"""


class TestFlow(unittest.TestCase):
    def test_text(self):
        src = r'''
int i;
#include <bad//name>
#include ""
#define int a
#undef __RESERVED
#define F(x) x+1
F(
#if 2
  1
#endif
)
#define JOIN(x) #x ## x + (x)
#define LOCAL 4
JOIN(LOCAL)
#wrong
#endif
typedef void callback(void);
const callback *bad;
#define VALUE(x) _Generic((x), int:1, default:0)
int n = _Generic(1, const int:1, default:0);
#include <tgmath.h>
pow(2.0f, 3.0);
sin(true);
atomic_store_explicit(p, 1, memory_order_relaxed);
char ch;
if (ch == EOF) {}
errno = 2; strtol(s, 0, 10);
strlen(s); if (errno != 0) {}
'''
        expected = {x for x in CHECKS if x.startswith('20.')}
        expected.update("17.13 21.22 21.23 21.25 22.7 22.8 22.10 23.4 23.7".split())
        self.assertEqual(check_text(src), expected)
        clean = '''
#ifndef PROJECT_GUARD
#define PROJECT_GUARD
#include "good.h"
#define F(x) ((x) + 1)
#define PICK(x) _Generic((x), int:(x), default:0)
#if 1
/* #undef __MACRO */
int a = F(0);
#endif
#endif
'''
        self.assertEqual(set(), check_text(clean))

    def test_structure(self):
        bad = """
_Noreturn int die(void);
void sink(int a[8]);
void g(void) {}
void forever(void) { for (;;) {} }
struct S { int a[2]; };
struct S make(void);
int f(int x, int y) {
    int a[2] = {x++, 1};
    int b[2];
    int (*p)[x];
    void (*fp)(void) = g;
    y = x++;
    if (x && ++y) {}
    if (1) {}
    if (x) {}
    for (float t=0; t<3; t++) {}
    for (x=1;;) { if (y) {break;} break; }
    if (y > 0) {goto inner;}
    { inner: y=1; }
    switch (x) { y=2; case 0: {case 1: break;} default: break; }
    sink(a);
    int *q = make().a;
    return a[5] + (a - b) + (a > b);
}
"""
        self.assertLessEqual(set("13.1 13.3 13.5 14.1 14.2 14.3 14.4 15.3 15.4 16.1 16.2 17.5 17.10 17.11 17.12 18.1 18.2 18.3 18.9 18.10".split()), check_ast(bad))
        self.assertEqual(set(), check_ast("""
void g(void) {}
void sink(int a[8]);
int f(int x) {
    int a[8] = {0};
    void (*fp)(void) = &g;
    if (x != 0) { fp(); }
    for (int t=0; t<3; ++t) { a[t] = x; }
    sink(a);
    switch (x) { case 0: break; default: return 2; }
    return a[7];
}
"""))

    def test_array_lifetime(self):
        prefix = "struct S {int a[2];}; struct S make(void); struct S *borrow(void); "
        self.assertIn("18.9", check_ast(prefix + "void f(void){int *p=make().a;}"))
        self.assertNotIn("18.9", check_ast(prefix + "void f(void){int *p=borrow()->a;}"))
        self.assertNotIn("18.9", check_ast(prefix + "void f(void){struct S s=make(); int *p=s.a;}"))

    def test_library(self):
        src = HEADER + """
long bad(void) {
    char a[2];
    int b[3];
    double d[2];
    isspace(-2);
    memcmp("x", "y", 1);
    memcpy(a, a, 1);
    memcpy(a, b, 1);
    memcmp(d, d, 1);
    strcpy(a, "abc");
    memcpy(a, "abc", 4);
    *getenv("x") = 'a';
    char *s = getenv("a");
    getenv("b");
    char c = *s;
    malloc(3);
    free(a);
    FILE *p = fopen("a", "r");
    FILE *q = fopen("a", "w");
    fputc(1, p);
    fclose(p);
    fclose(p);
    FILE file = *q;
    return strtol("9", 0, 10);
}
"""
        self.assertLessEqual(set("19.1 21.13 21.14 21.15 21.16 21.17 21.18 21.19 21.20 22.1 22.2 22.3 22.4 22.5 22.6 22.9".split()), check_ast(src))
        self.assertEqual(set(), check_ast(HEADER + """
void good(void) {
    char a[5], b[5] = {0};
    memcpy(a,b,5);
    strcpy(a,"abc");
    void *p = malloc(8);
    free(p);
    FILE *f = fopen("x", "w");
    fputc(1,f);
    fclose(f);
}
"""))

    def test_threads(self):
        bad = HEADER + """
void f(void) {
    thrd_t t, u;
    t=u;
    thrd_detach(t);
    thrd_detach(t);
    mtx_t m, n;
    cnd_t c;
    tss_t k;
    mtx_init(&m, mtx_plain);
    mtx_timedlock(&m, 0);
    mtx_lock(&m);
    mtx_lock(&m);
    mtx_destroy(&m);
    mtx_lock(&m);
    mtx_unlock(&m);
    mtx_unlock(&m);
    cnd_wait(&c, &m);
    cnd_wait(&c, &n);
    tss_delete(k);
    tss_get(k);
    mtx_lock(&n);
    return;
}
"""
        self.assertLessEqual({'21.26'} | {'22.' + str(i) for i in range(11, 21)}, check_ast(bad))
        self.assertEqual(set(), check_ast(HEADER + """
static mtx_t m;
void f(void) { mtx_init(&m, mtx_plain); mtx_lock(&m); mtx_unlock(&m); mtx_destroy(&m); }
"""))

    def test_generic(self):
        bad = """
int f(int x, int *p) {
    int a = _Generic(x++, default: 0);
    int b = _Generic(p, void *: 1, default: 2, int: 3);
    return _Generic(x > 0, int: 3, default: 0);
}
"""
        self.assertLessEqual(set("23.1 23.2 23.3 23.5 23.6 23.8".split()), check_ast(bad))
        self.assertEqual(set(), check_ast("""
#define PICK(x) _Generic((x), int: (x), default: 0)
int f(int n) { return PICK(n); }
"""))

    def test_implicit(self):
        from tools.ci.misra2025 import analyze
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / 'f.c').write_text("int f(void){return missing();}")
            with self.assertRaisesRegex(ValueError, "missing"):
                analyze(Path('f.c'), Path(tmp), extended=True)
