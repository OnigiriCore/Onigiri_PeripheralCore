"""Positive and negative controls for the C11 declaration and type checks."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from tools.ci.misra_types import CHECKS, expressions, lexical, scan


def lex(text):
    found = set()
    lexical(text, lambda r, _: found.add(r))
    return found


def node(kind, typ, *inner, **attrs):
    return dict(kind=kind, type={'qualType': typ}, inner=list(inner), **attrs)


def expr(n, incomplete=()):
    hits = set()
    expressions(n, hits.add, '', incomplete)
    return hits


class TypeControls(unittest.TestCase):
    def test_lexical(self):
        common = 'Z' * 63
        for rule, bad, good in [
            ('1.4', '#define __STDC_WANT_LIB_EXT1__ 1', '#define __STDC_WANT_LIB_EXT1__ 0'),
            ('3.2', '// x\\\ny\n', '/* x\\\ny */'),
            ('4.1', r'"\x12Z"', r'"\x12" "Z"'),
            ('4.2', '??=', '? ?='),
            ('5.4', f'#define {common}x 1\n#define {common}y 2', '#define X 1\n#define Y 2'),
            ('7.1', '077u', '0u 0.01 0x07 /* 077 */ "077"'),
            ('7.3', '123ul', '123UL'),
            ('7.5', 'UINT32_C(0x01u)', 'UINT32_C(0x01)'),
            ('7.5', 'INT32_C(2147483648)', 'INT32_C(2147483647)'),
            ('7.6', 'UINT16_C(1)', 'UINT32_C(1)'),
            ('8.15', '_Alignas(8) extern int x;\nint x;', 'extern int x;\nint x;'),
            ('8.16', '_Alignas(0)', '_Alignas(4)'),
            ('8.17', '_Alignas(8) _Alignas(4)', '_Alignas(8)'),
            ('9.5', 'int a[] = {[1]=1};', 'int a[2] = {[1]=1};'),
            ('9.6', '{.a.b=1,2}', '{.a.b=1,.c=2}'),
            ('9.7', '{_Atomic int a;return a;}', '{_Atomic int a=1;return a;}'),
            ('11.10', '_Atomic void *p;', 'void *p;'),
        ]:
            with self.subTest(rule=rule):
                self.assertIn(rule, lex(bad))
                self.assertNotIn(rule, lex(good))

    def test_expression_boundaries(self):
        i = node('DeclRefExpr', 'int')
        u = node('DeclRefExpr', 'unsigned int')
        wide = node('DeclRefExpr', 'long')
        b = node('DeclRefExpr', '_Bool')
        char = node('DeclRefExpr', 'char')
        add = node('BinaryOperator', 'int', i, i, opcode='+')
        unsigned = node('IntegerLiteral', 'unsigned int', value='4294967295')
        one = node('IntegerLiteral', 'unsigned int', value='1')
        zero = node('IntegerLiteral', 'int', value='0')
        for rule, n in [
            ('7.4', node('VarDecl', 'char *', node('StringLiteral', 'char[3]'), init='c')),
            ('9.3', node('VarDecl', 'int[3]', node('InitListExpr','int[3]', array_filler=[one]), init='c')),
            ('10.1', node('UnaryOperator', 'int', b, opcode='~')),
            ('10.2', node('BinaryOperator', 'int', char, i, opcode='*')),
            ('10.3', node('VarDecl', 'uint8_t', unsigned, init='c')),
            ('10.4', node('BinaryOperator', 'unsigned int', i, u, opcode='+')),
            ('10.5', node('CStyleCastExpr', 'double', b)),
            ('10.6', node('BinaryOperator', 'long', wide, add, opcode='=')),
            ('10.7', node('BinaryOperator', 'long', wide, add, opcode='+')),
            ('10.8', node('CStyleCastExpr', 'long', add)),
            ('11.9', node('ImplicitCastExpr', 'int *', zero, castKind='NullToPointer')),
            ('12.4', node('BinaryOperator', 'unsigned int', unsigned, one, opcode='+')),
            ('12.6', node('MemberExpr','int',node('DeclRefExpr','_Atomic(struct X) *'))),
        ]:
            with self.subTest(rule=rule):
                self.assertIn(rule, expr(n))
        self.assertFalse(expr(node('VarDecl', 'int[3]', node('InitListExpr','int[3]', array_filler=[zero]), init='c')))
        self.assertFalse(expr(node('VarDecl', 'const char *', node('StringLiteral', 'char[3]'), init='c')))
        self.assertFalse(expr(add))
        self.assertFalse(expr(node('BinaryOperator', 'unsigned int', one, one, opcode='+')))

    def test_pointer_conversions(self):
        for rule, a, b, cast in [
            ('11.1', 'int (*)(void)', 'int *', 'BitCast'),
            ('11.2', 'struct F *', 'int *', 'BitCast'),
            ('11.3', 'int *', 'float *', 'BitCast'),
            ('11.4', 'int *', 'long', 'PointerToIntegral'),
            ('11.5', 'void *', 'int *', 'BitCast'),
            ('11.6', 'void *', 'long', 'PointerToIntegral'),
        ]:
            value = node('DeclRefExpr', a)
            self.assertIn(rule, expr(node('CStyleCastExpr', b, value, castKind=cast), {'struct F *'}))
            self.assertNotIn(rule, expr(node('CStyleCastExpr', a, value, castKind='NoOp')))

    @staticmethod
    def real(code, header='', other=''):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d).resolve()
            (root / 'a.h').write_text(header)
            (root / 'b.h').write_text(other)
            (root / 'a.c').write_text('#include "a.h"\n#include "b.h"\n' + code)
            result = subprocess.run(['clang', '-std=c11', '-fsyntax-only', '-Xclang',
                                     '-ast-dump=json', 'a.c'], cwd=root, check=True,
                                    capture_output=True, text=True)
            hits = set()
            scan(json.loads(result.stdout), Path('a.c'), root, (), lambda r, f, n: hits.add(r))
            return hits

    def test_real_declarations(self):
        self.assertFalse(self.real("int f(const int *p){return *p;}", "int f(const int *p);"))
        hits = self.real("int f(int *p){return *p;}", "int f(int *x);", "int f(int *x);")
        self.assertLessEqual({'8.3','8.5','8.13'}, hits)
        hits = self.real("int g(void){return 1;} static int a; int f(void){return a;} int b(int);")
        self.assertLessEqual({'8.2','8.4','8.9'}, hits)
        hits = self.real("static int x; extern int x; enum E {X=2,Y=1,Z}; struct Unused {int bit:3;};")
        self.assertLessEqual({'8.8','8.12','2.4','6.1'}, hits)
        hits = self.real("int a[3]={1,2}; char *p=\"a\"; unsigned x=0xffffffff;")
        self.assertLessEqual({'9.3','7.4','7.2'}, hits)
        self.assertFalse(self.real('int a[3]={0}; const char *p="a"; unsigned x=0xffffffffu;',
                                   'extern int a[3]; extern const char *p; extern unsigned x;'))

    def test_real_collisions(self):
        prefix = 'Z' * 63
        hits = self.real(f"#define {prefix}a 1\nint {prefix}b, {prefix}c;")
        self.assertLessEqual({'5.1','5.2','5.5'}, hits)
        hits = self.real("typedef int T; struct S {int a;}; static int x; int y; "
                         "void f(void){int T, x, y; struct S {int b;};}")
        self.assertLessEqual({'5.6','5.7','5.8','5.9'}, hits)

    def test_real_diagnostics(self):
        text = 'a'*4100
        hits = self.real('#define UNUSED 1\nint _Reserved; char s[]="' + text + '"; '
                         'int a[2][2]={1,2,3,4}; int f(){int x; 1+2; return 1/0; x=2;}')
        self.assertLessEqual({'1.1','1.3','1.5','2.1','2.2','2.5','5.10','9.2'}, hits)
        self.assertLessEqual({'2.8','12.1'}, self.real('int f(int a){int x; return a << a+1;}'))
        self.assertEqual(len(CHECKS), 64)
