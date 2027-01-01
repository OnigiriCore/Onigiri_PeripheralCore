import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from tools.ci.misra_directives import CHECKS, scan, _lexical


class DirectiveChecks(unittest.TestCase):
    def test_spelling(self):
        for source, expected in (
            ("#ifndef A\n#define A\n#endif\n", set()),
            ("#pragma once\nvoid f(void);", set()),
            ("#ifndef A\n#define B\n#endif", {"4.10"}),
            ("#ifndef A\n#define A\n#endif\nvoid f(void);", {"4.10"}),
            ("#pragma once\n// return x;", {"4.4"}),
            ('#pragma once\n#define S "// return x;"', set()),
            ("#pragma once\n#define SAME(x) ((x)+1)", {"4.9"}),
            ("#pragma once\n#define TYPE(x) _Generic(x, default: 0)", set()),
        ):
            findings = set()
            _lexical("a.h", source.encode(), lambda rule, *_: findings.add(rule))
            self.assertEqual(findings, {"Dir " + k for k in expected}, source)

    def check(self, src, header=""):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / "a.c").write_text(src)
            (root / "a.h").write_text(header)
            data = subprocess.check_output(["clang", "-std=c11", "-fsyntax-only", "-Xclang",
                                            "-ast-dump=json", "a.c"], cwd=root, stderr=subprocess.PIPE)
            hits = set()
            scan(json.loads(data), Path("a.c"), root, (), lambda *hit: hits.add(hit))
            return {rule for rule, _, _ in hits}

    def test_controls(self):
        src = """
#include "a.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#define DOUBLE(x) ((x) + (x))
typedef enum { OK } mcu_hal_status_t;
mcu_hal_status_t send_status(void);
void mtx_lock(void *);
void test(void *p, char *s) {
    /* return foo; */
    int n0 = -1 >> 2;
    int nO = 1 / 0;
    double d = 2.0 / 0.0;
    (void)send_status();
    (void)strlen(NULL);
    s[getchar()] = 'a';
    mtx_lock(p);
    mtx_lock(p);
    free(p);
    free(p);
}
void mix(void) {
    __asm__("");
    (void)test;
}
"""
        self.assertEqual(self.check(src, "void helper(void);"), set(CHECKS))

    def test_exceptions(self):
        src = """
#include "a.h"
#include <stdint.h>
#include <string.h>
struct bits { unsigned flag : 1; };
int main(int argc, char *argv[]) {
    uint32_t s = 1u >> 1u;
    double d = 1.0 / 0.5;
    char a[4] = {0};
    (void)memset(a, 0, sizeof(a));
    return 0;
}
"""
        self.assertFalse(self.check(src, "#ifndef A_H\n#define A_H\nvoid helper(void);\n#endif\n"))

    def test_assembly_documentation(self):
        src = 'void wrapper(void) { /* barrier */ __asm__(""); }'
        self.assertEqual(self.check(src), {"Dir 1.2"})
