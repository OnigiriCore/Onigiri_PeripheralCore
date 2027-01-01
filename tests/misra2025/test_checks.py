from pathlib import Path
import tempfile
from collections import Counter
from tools.ci.misra_catalog import inventory, CATALOG
import unittest

from tools.ci.misra2025 import analyze, link_units, CHECKS, DIAGNOSTICS, HEADERS, enforce


class Checks(unittest.TestCase):
    def scan(self, source, header=""):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            (root / "a.h").write_text(header)
            (root / "a.c").write_text('#include "a.h"\n' + source)
            return analyze(Path("a.c"), root)[0]

    def test_all_rules(self):
        source = """
extern int y;
int g(void);
int f(int *p, int a) {
    union U { int x; unsigned y; } u;
    u.x = 1;
    int b = u.y;
    if (p) a++; else if (a) { goto end; }
    switch (a) { case 0: break; }
    a = (b++, b);
    if ((a = 2)) { g(); }
    p = p + 1;
    end: if (a) { goto end; } return f(p, a);
}
"""
        # Use real standard declarations for builtin names.
        source += """
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
void calls(void) {
    free(NULL); (void)puts("a"); (void)atoi("0"); (void)rand();
    (void)system(NULL); (void)clock(); qsort(NULL,0,1,NULL); exit(0);
}
"""
        hits = self.scan(source, "int tentative;\n")
        self.assertIn(("8.18", "a.h", 1), hits)
        self.assertEqual({r for r, _, _ in hits}, set("8.18 8.19 11.11 12.3 13.4 15.1 15.2 15.6 "
                             "15.7 16.4 16.6 17.2 17.7 17.8 18.4 19.2 19.3 "
                             "21.3 21.6 21.7 21.8 21.9 21.10 21.21 21.24".split()))

    def test_compiler_diagnostics(self):
        source = """
int f(int n, int unused) {
    int a[n];
    unused_label: a[0] = 1 << 50;
    (void)sizeof(n++);
    if(n) { return a[0]; }
}
"""
        self.assertEqual({r for r, _, _ in self.scan(source)}, set("2.6 2.7 12.2 13.6 17.4 18.8".split()))
        self.assertIn("12.2", {r for r, _, _ in self.scan("int f(void){return 1 << -1;}")})

    def test_clean(self):
        self.assertEqual(self.scan("""
int x = 1;
static int g(void);
static int g(void) { return 1; }
int f(int *p) {
    if (p != 0) { (void)g(); } else if (p == 0) { return 0; } else { return 2; }
    switch (*p) { case 0: break; default: break; }
    return g();
}
""", "extern int x;\nint f(int *p);\n"), set())

    def test_pointer_contexts(self):
        for expr in ("if(p){}", "while(p){}", "for(;p;){}", "do {} while (p);",
                     "(void)!p;", "(void)(p && 1);", "(void)(0 || p);",
                     "(void)(p ? 1 : 0);", "_Bool b = p;"):
            with self.subTest(expr=expr):
                self.assertIn("11.11", {r for r, _, _ in self.scan("void f(int *p) {" + expr + "}")})

    def test_union(self):
        prefix = "int f(void) { union U {int x; unsigned y; unsigned char bytes[4];} u = {.x=1}; "
        for body, flag in [("return u.x;", False), ("return u.bytes[0];", False),
                           ("return u.y;", True), ("u.y = 2; return u.y;", False),
                           ("u.y = 2; return u.x;", True)]:
            with self.subTest(body=body):
                self.assertEqual("19.3" in {r for r, _, _ in self.scan(prefix + body + "}")}, flag)

    def test_nested_switch(self):
        hits = self.scan("void f(int x){switch(x){case 1:switch(x){default:break;} break;}}")
        self.assertIn(("16.4", "a.c", 2), hits)

    def test_fails_closed(self):
        with self.assertRaisesRegex(ValueError, "Clang failed"):
            self.scan("int broken( {")
        with self.assertRaises(ValueError):
            self.scan("int only_data;")

    def test_more_rules(self):
        hits = self.scan('''
#include <stdlib.h>
#include <threads.h>
extern int table[];
union Flags { signed int f:1; unsigned u; };
struct A { int n; char tail[]; };
inline int ident(int i) { return i; }
int f(int ***p, int * restrict q, _Bool flag) {
    switch (flag) { case 0: break; default: break; case 1: break; }
    (void)malloc(5);
    (void)thrd_create((thrd_t *)q, 0, 0);
    return ***p;
}
''')
        self.assertLessEqual(set("6.2 6.3 8.10 8.11 8.14 16.5 16.7 18.5 18.7".split())
                             | {"Dir 4.12", "Dir 5.3"}, {r for r, _, _ in hits})

    def test_active_headers(self):
        src = ''.join('#include <' + h + '>\n' for h in HEADERS)
        self.assertEqual({r for r, _, _ in self.scan(src + 'void f(void){}')}, set(HEADERS.values()))
        self.assertFalse(self.scan('#if 0\n' + src + '#endif\nvoid f(void){}'))

    def test_extended_diagnostics(self):
        src = '''
#if MISSING_FLAG
#endif
/* a /* b */
int outer;
_Noreturn void done(void) { return; }
int *f(int x, int a[5], const int *q) {
    typedef int Local;
    int outer;
    int b[2] = {[0]=1, [0]=2};
    int *z = (int *)q;
    switch (x) { case 1: *z = 2; default: break; }
    int i = outer;
    i = i++ + i;
    *z += sizeof(a) + b[0];
    return &i;
}
'''
        found = {r for r, _, _ in self.scan(src)}
        self.assertLessEqual(set("2.3 3.1 5.3 9.1 9.4 11.8 12.5 13.2 16.3 17.9 18.6 20.9".split()), found)

    def test_inventory_and_enforcement(self):
        rows, checks = inventory(CHECKS, Counter())
        self.assertEqual(len(checks), 217)
        self.assertEqual(sum(r['id'].startswith('Dir ') for r in rows), 22)
        self.assertEqual(sum(r['id'].startswith('Rule ') for r in rows), 201)
        self.assertEqual([r['id'] for r in rows if r['status'] == 'DISAPPLIED'], ['Rule 15.5'])
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 'catalog.csv'
            p.write_text(CATALOG.read_text().replace('Rule 8.18,Required', 'Rule 8.19,Required'))
            with self.assertRaises(ValueError):
                inventory(CHECKS, Counter(), p)
        enforce(set())
        for source in ['void f(int *p){if(p){return;}}', 'void f(void){goto end; end:return;}']:
            with self.assertRaises(SystemExit):
                enforce(self.scan(source))

    def test_duplicate_definitions(self):
        import subprocess
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for file in ["a.c", "b.c"]:
                (root / file).write_text("int shared;")
            with self.assertRaises(subprocess.CalledProcessError):
                link_units(root, ["a.c", "b.c"])
            (root / "b.c").write_text("extern int shared;")
            link_units(root, ["a.c", "b.c"])

    def test_real_gate_mutation(self):
        import json
        import os
        import subprocess
        import sys
        root = Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory() as tmp:
            sandbox = Path(tmp)
            (sandbox / "include").mkdir()
            names = "adc_math foc_core lan9253_esc pwm_math pwm_unsupported time touch".split()
            (sandbox / "include/fixture.h").write_text(
                "#ifndef FIXTURE_H\n#define FIXTURE_H\n#include <stddef.h>\n#include <stdint.h>\n"
                + "".join(f"void fixture_{name}(void);\n" for name in names)
                + "int32_t ci_probe(int32_t *p);\n#endif\n")
            (sandbox / "src/core").mkdir(parents=True)
            for name in names:
                (sandbox / "src/core" / (name + ".c")).write_text('#include "fixture.h"\nvoid fixture_' + name + "(void) {}\n")
            script = root / "tools/ci/misra2025.py"
            probe = sandbox / "src/core/nested/ci_control.c"
            probe.parent.mkdir()
            for expr, code in (("p", 1), ("p != NULL", 0)):
                probe.write_text('#include "fixture.h"\nint32_t ci_probe(int32_t *p){if (' + expr + ") {return 1;} return 0;}\n")
                env = os.environ.copy()
                env.pop("GITHUB_STEP_SUMMARY", None)
                result = subprocess.run([sys.executable, str(script), "--gate"], cwd=sandbox,
                                        capture_output=True, env=env, timeout=90)
                self.assertEqual(result.returncode, code, result.stderr)
                report = json.loads((sandbox / "build/misra2025.json").read_text())
                self.assertEqual([h["rule"] for h in report["findings"]], ["11.11"] if code else [])
