"""C11 portable-core candidate checks. No target ABI or whole-program inference."""
from collections import defaultdict
from pathlib import Path
import re
import subprocess

WARN = {
    "overlength-strings": "1.1", "division-by-zero": "1.3", "array-bounds": "1.3",
    "implicit-int": "8.1", "strict-prototypes": "1.5", "unreachable-code": "2.1", "unused-value": "2.2",
    "unused-macros": "2.5", "unused-variable": "2.8", "reserved-identifier": "5.10",
    "missing-braces": "9.2", "parentheses": "12.1", "shift-op-parentheses": "12.1",
}
CHECKS = {
    r: 'Host Clang ' + ', '.join('-W' + w for w in WARN if WARN[w] == r)
    for r in sorted(set(WARN.values()))
}
CHECKS.update({
    "1.4": "nonzero literal Annex K request",
    "2.4": "file-scope tags without a second spelling in their C file",
    "3.2": "literal backslash-newline within // comment",
    "4.1": "unseparated hex/octal escape followed by an ordinary character",
    "4.2": "trigraph spelling in project source",
    "5.1": "distinct file-scope external names sharing 31 initial characters in one TU",
    "5.2": "ordinary file-scope names sharing 63 initial characters in one TU",
    "5.4": "distinct macro definitions sharing 63 initial characters in one file",
    "5.5": "ordinary identifiers colliding with a same-file macro prefix (63 characters)",
    "5.6": "file typedef reused as local variable or parameter name",
    "5.7": "reused tag on a nested complete record",
    "5.8": "file-scope external symbol reused as a local declaration",
    "5.9": "file-scope internal symbol reused as a local declaration",
    "6.1": "plain int bit-field with no explicit signedness",
    "7.1": "octal literal token",
    "7.2": "unsigned host integer literal lacking U suffix outside macro expansions",
    "7.3": "lowercase l suffix on an integer or decimal floating literal",
    "7.4": "writable char pointer initialized by direct string literal",
    "7.5": "literal INTn_C or UINTn_C argument syntax and range, widths 8/16/32/64",
    "7.6": "8- or 16-bit integer constant macro under 32-bit int model",
    "8.2": "unnamed ordinary function parameters or empty parameter lists",
    "8.3": "function parameter names and qualified spelling across declarations in one TU",
    "8.4": "ordinary external function definition lacking previous declaration",
    "8.5": "external prototype repeated across project headers in one TU",
    "8.8": "later declaration missing static on file-scope internal identifier",
    "8.9": "file-static object referenced only within one function in its C file",
    "8.12": "implicit enumerator duplicating a preceding value",
    "8.13": "single-use pointer parameter directly dereferenced in a return statement",
    "8.15": "different literal alignment spellings on simple declarations in the same file",
    "9.7": "automatic _Atomic scalar directly read or assigned after uninitialized declaration",
    "8.16": "literal _Alignas(0)",
    "8.17": "consecutive explicit _Alignas specifiers",
    "9.3": "partial one-dimensional numeric-bound array initializer, no designators",
    "9.5": "omitted direct array bound with first initializer designated",
    "9.6": "chained designator followed directly by positional initializer",
    "10.1": "bitwise complement or shift of a direct _Bool object",
    "10.2": "multiplication or division with a plain char variable",
    "10.3": "out-of-range positive literal initializing exact-width integer object",
    "10.4": "mixed signed/unsigned int variables in direct arithmetic",
    "10.5": "explicit cast between _Bool and floating object",
    "10.6": "direct 32-bit int variable sum assigned to 64-bit integer",
    "10.7": "direct 32-bit int variable sum combined with 64-bit variable",
    "10.8": "explicit widening of direct 32-bit int variable sum to 64 bits",
    "11.1": "explicit conversion between function and object pointer",
    "11.2": "explicit pointer conversion from forward-declared record to unrelated object",
    "11.3": "explicit pointer cast between distinct non-character scalar object types",
    "11.4": "explicit non-null integer/object pointer cast",
    "11.5": "void pointer converted to object pointer except null pointer constants",
    "11.6": "explicit non-null integer/void pointer cast",
    "11.9": "integer zero used directly as a null pointer constant",
    "11.10": "literal _Atomic void pointer spelling",
    "12.4": "literal unsigned int binary sum, difference or product wrapping at 32 bits",
    "12.6": "member reached through pointer to atomic structure",
})

# File-oriented rules also inspect inactive source. Preserve positions when masking.
TOKENS = re.compile(r'''//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*' ''', re.S | re.X)
NUMBER = r'(?:0[xX][0-9a-fA-F]+|[0-9]+)'
PATTERNS = {
    "1.4": r'^[ \t]*#[ \t]*define\s+__STDC_WANT_LIB_EXT1__\s+[1-9]',
    "7.1": r'\b0[0-7]+[uUlL]*\b(?!\.)',
    "7.3": rf'\b{NUMBER}(?:\.\d+)?[uU]?l[lLuU]?\b',
    "8.16": r'\b_Alignas\s*\(\s*0[uU]?\s*\)',
    "8.17": r'\b_Alignas\s*\([^()]+\)\s*_Alignas\s*\(',
    "9.7": r'(?:[{};])\s*_Atomic\s+(?:unsigned\s+)?(?:int|short|long)\s+(\w+)\s*;\s*(?:return\s+)?\1\s*(?:;|=[^=])',
    "9.5": r'\[\s*\]\s*=\s*\{\s*\[',
    "9.6": r'(?:\.\w+|\[\d+\])\s*(?:\.\w+|\[\d+\])\s*=\s*[^,{}]+,\s*\w',
    "11.10": r'\b(?:_Atomic\s+void|void\s+_Atomic)\s*\*',
}


def lexical(data, hit):
    def mask(m):
        token = m.group()
        if token.startswith('//') and token.rstrip('\r').endswith('\\'):
            hit('3.2', m.start())
        if token[0] in "'\"":
            for e in re.finditer(r'\\(?:[0-7]{1,3}|x[0-9a-fA-F]+|.)', token):
                if len(e.group()) >= 2 and e.group()[1] in '01234567x' and e.end() < len(token)-1 and token[e.end()] != '\\':
                    hit('4.1', m.start()+e.start())
        return re.sub(r'[^\n]', ' ', token)
    for m in re.finditer(r"\?\?[=/'()!<>-]", data):
        hit("4.2", m.start())
    code = TOKENS.sub(mask, data)
    for rule, pattern in PATTERNS.items():
        for m in re.finditer(pattern, code, re.M):
            if rule == '7.1' and m.start() and code[m.start()-1] == '.':
                continue
            hit(rule, m.start())
    alignments = {}
    for m in re.finditer(r'^[ \t]*(?:_Alignas\s*\(\s*(\w+)\s*\)\s*)?(?:extern\s+)?(?:int|short|long|char)\s+(\w+)\s*;', code, re.M):
        if alignments.setdefault(m[2], m[1]) != m[1]:
            hit('8.15', m.start())
    macros = {}
    for m in re.finditer(r'^[ \t]*#\s*define\s+(\w+)', code, re.M):
        name = m[1]
        if macros.setdefault(name[:63], name) != name:
            hit('5.4', m.start())
    for m in re.finditer(r'\b(U?)INT(8|16|32|64)_C\s*\(([^)]*)\)', code):
        bits, arg = int(m[2]), m[3].strip()
        if bits < 32:
            hit('7.6', m.start())
        try:
            val = int(arg, 8 if re.fullmatch('0[0-7]+', arg) else 0)
        except ValueError:
            val = -1
        if not re.fullmatch(NUMBER, arg) or not 0 <= val < (1 << (bits - int(not m[1]))):
            hit('7.5', m.start())
    return code, macros


def children(n):
    return n.get("inner", [])


def kind(n):
    return n.get('kind', '')


def canonical(n):
    t = n.get('type', {})
    return t.get('desugaredQualType', t.get('qualType', '')).removeprefix('const ')


def direct(n):
    while kind(n) in ('ImplicitCastExpr', 'ParenExpr', 'ConstantExpr') and children(n):
        n = children(n)[0]
    return n


def var_type(n):
    x = direct(n)
    return canonical(x) if kind(x) in ('DeclRefExpr', 'MemberExpr') else ''


I32 = {'int', 'unsigned int'}
I64 = {'long', 'unsigned long', 'long long', 'unsigned long long'}


def sum32(n):
    n = direct(n)
    if kind(n) != 'BinaryOperator' or n.get('opcode') != '+':
        return False
    a, b = children(n)
    return var_type(a) in I32 and var_type(a) == var_type(b)


def expressions(n, hit, text, incomplete):
    k, op, c = kind(n), n.get('opcode'), children(n)
    if k == 'MemberExpr' and c and canonical(c[0]).startswith('_Atomic('):
        hit("12.6")
    if k == 'UnaryOperator' and op == '~' and var_type(c[0]) == '_Bool':
        hit('10.1')
    if k == 'BinaryOperator':
        a, b = c
        ta, tb = var_type(a), var_type(b)
        if op in ('<<', '>>') and '_Bool' in (ta, tb):
            hit('10.1')
        if op in ('*', '/') and 'char' in (ta, tb):
            hit('10.2')
        if op in ('+', '-', '*', '/', '%'):
            if {ta, tb} == I32:
                hit('10.4')
            if (ta in I64 and sum32(b)) or (tb in I64 and sum32(a)):
                hit('10.7')
        if op == '=' and ta in I64 and sum32(b):
            hit('10.6')
        if op in ('+', '-', '*') and canonical(n) == 'unsigned int':
            x, y = direct(a), direct(b)
            if all(kind(v) == 'IntegerLiteral' and canonical(v) == 'unsigned int' for v in (x, y)):
                u, v = int(x['value']), int(y['value'])
                if not 0 <= {'+': u+v, '-': u-v, '*': u*v}[op] < 2**32:
                    hit('12.4')
    if k == 'VarDecl' and n.get('init') and c:
        v = direct(c[-1])
        if n['type'].get('qualType') == 'char *' and kind(v) == 'StringLiteral':
            hit('7.4')
        if canonical(n) in I64 and sum32(c[-1]):
            hit('10.6')
        mt = re.fullmatch(r'(?:const )?(u?)int(8|16|32|64)_t', n['type']['qualType'])
        if mt and kind(v) == 'IntegerLiteral' and int(v['value']) >= 1 << (int(mt[2]) - int(not mt[1])):
            hit('10.3')
        if kind(v) == 'InitListExpr':
            arr = re.fullmatch(r'[^\[\]]+\[([0-9]+)\]', canonical(n))
            if arr and 'array_filler' in v and '[' not in text.partition('=')[2]:
                init = [i for i in v['array_filler'] if kind(i) != 'ImplicitValueInitExpr']
                if (0 < len(init) < int(arr[1]) and
                        not (len(init) == 1 and kind(direct(init[0])) == 'IntegerLiteral'
                             and direct(init[0]).get('value') == '0')):
                    hit('9.3')
    if k not in ('ImplicitCastExpr', 'CStyleCastExpr') or not c:
        return
    src = direct(c[0])
    a, b = canonical(src), canonical(n)
    if n.get('castKind') == 'NullToPointer':
        if kind(src) == 'IntegerLiteral' and src.get('value') == '0':
            hit('11.9')
        return
    if a == 'void *' and b.endswith('*') and b not in ('void *', 'const void *'):
        if not (kind(src) == 'CStyleCastExpr' and src.get('castKind') == 'NullToPointer'):
            hit('11.5')
    if k != 'CStyleCastExpr':
        return
    if '_Bool' in (a, b) and any(t in ('float', 'double') for t in (a, b)):
        hit('10.5')
    if b in I64 and sum32(c[0]):
        hit('10.8')
    if ('(*)' in a and b.endswith('*')) or ('(*)' in b and a.endswith('*')):
        hit('11.1')
    if a in incomplete and b.endswith('*') and b not in (a, 'void *'):
        hit('11.2')
    scalar = re.compile(r'(?:(?:unsigned|signed) )?(?:int|short|long|long long|float|double) \*')
    if a != b and scalar.fullmatch(a) and scalar.fullmatch(b):
        hit('11.3')
    if n.get('castKind') in ('PointerToIntegral', 'IntegralToPointer') and '(*)' not in a+b:
        hit('11.6' if 'void *' in (a, b) else '11.4')


def scan(tree, source, root, flags, emit):
    """Analyze one project TU and its included file-scope declarations."""
    root = Path(root).resolve()
    source = (root / source).resolve()
    proc = subprocess.run(
        ['clang', '-std=c11', '-Iinclude', *flags, '-fsyntax-only', '-fno-color-diagnostics',
         '-Werror=unknown-warning-option', *('-W' + k for k in WARN), str(source)],
        cwd=root, capture_output=True, text=True, timeout=120, check=True)
    for line in proc.stderr.splitlines():
        m = re.match(r'^(.+?):(\d+):\d+: warning: .* \[-W([^]]+)\]$', line)
        if m and m[3] in WARN:
            path = (root / m[1]).resolve()
            if path.is_relative_to(root):
                emit(WARN[m[3]], path.relative_to(root).as_posix(), int(m[2]))

    signatures, storage, ordinary, external = {}, {}, {}, {}
    names, tags, incomplete = {}, set(), set()
    static_objs, users, files = {}, defaultdict(set), {}
    proto = {}
    current = ''
    for decl in children(tree):
        loc = decl.get('loc', {})
        loc = loc.get('expansionLoc', loc)
        current = loc.get('file', current)
        if not current or current.startswith('<') or decl.get('isImplicit'):
            continue
        path = (root / current).resolve()
        if not path.is_relative_to(root):
            continue
        file = path.relative_to(root).as_posix()
        data = files.get(path)
        if data is None:
            raw = path.read_bytes().decode('latin1')
            data = lexical(raw, lambda r, i: emit(r, file, raw.count('\n', 0, i)+1))
            files[path] = data
        code, macros = data

        def visit(n, top=False):
            k, name, c = kind(n), n.get('name', ''), children(n)
            region = n.get('range', {})
            start = n.get('loc') or region.get('begin', {})
            from_macro = 'expansionLoc' in start
            start = start.get('expansionLoc', start)
            end = region.get('end', {})
            end = end.get('expansionLoc', end)
            at = start.get('offset', 0)
            line = code.count('\n', 0, at) + 1

            def hit(rule):
                if 'offset' in start and (not start.get('file') or (root / start['file']).resolve() == path):
                    emit(rule, file, line)

            fragment = code[at:end.get('offset', at) + end.get('tokLen', 1)]
            if k == 'RecordDecl' and name:
                tag = n['tagUsed'] + ' ' + name + ' *'
                if n.get('completeDefinition'):
                    if name in tags and not top:
                        hit('5.7')
                    tags.add(name)
                    incomplete.discard(tag)
                else:
                    incomplete.add(tag)
            if k in ('RecordDecl', 'EnumDecl') and top and path == source and name:
                if len(re.findall(r'\b' + re.escape(name) + r'\b', code)) == 1:
                    hit('2.4')
            if k == 'EnumDecl':
                seen = set()
                value = -1
                for x in c:
                    if kind(x) != 'EnumConstantDecl':
                        continue
                    if children(x):
                        expr = children(x)[0]
                        while children(expr) and 'value' not in expr:
                            expr = children(expr)[0]
                        if 'value' not in expr:
                            break
                        value = int(expr['value'])
                    else:
                        value += 1
                        if value in seen:
                            hit('8.12')
                    seen.add(value)
            if k == 'FieldDecl' and n.get('isBitfield'):
                if name and re.search(r'\bint\s*$', code[:at]) and not re.search(r'\b(?:un)?signed\s+int\s*$', code[:at]):
                    hit('6.1')
            if name and k in ('FunctionDecl', 'VarDecl', 'TypedefDecl', 'ParmVarDecl'):
                if name[:63] in macros and macros[name[:63]] != name:
                    hit('5.5')
                if top:
                    if ordinary.setdefault(name[:63], name) != name:
                        hit('5.2')
                    if k == 'TypedefDecl':
                        names[name] = '5.6'
                    else:
                        static = n.get('storageClass') == 'static'
                        if storage.get(name) and not static:
                            hit('8.8')
                        storage[name] = static
                        names[name] = '5.9' if static else '5.8'
                        if not static and external.setdefault(name[:31], name) != name:
                            hit('5.1')
                        if k == 'VarDecl' and static and path == source:
                            static_objs[n['id']] = (file, line)
                elif name in names and k in ('VarDecl', 'ParmVarDecl') and n.get('storageClass') != 'extern':
                    hit(names[name])
            if k == 'DeclRefExpr':
                ident = n.get('referencedDecl', {}).get('id')
                users[ident].add(decl.get('id'))
            if k == 'FunctionDecl':
                params = [(x.get('name'), x['type']['qualType']) for x in c if kind(x) == 'ParmVarDecl']
                if any(not p[0] for p in params) or n['type']['qualType'].endswith('()'):
                    hit('8.2')
                if signatures.setdefault(name, params) != params:
                    hit('8.3')
                body = any(kind(x) == 'CompoundStmt' for x in c)
                if body:
                    for param, typ in params:
                        if param and typ.endswith(' *') and 'const' not in typ:
                            ident = re.escape(param)
                            if (len(re.findall(r'\b' + ident + r'\b', fragment)) == 2 and
                                    re.search(r'\breturn\s+\*\s*' + ident + r'\s*;', fragment)):
                                hit('8.13')
                if n.get('storageClass') != 'static':
                    if body and not n.get('previousDecl') and name != 'main':
                        hit('8.4')
                    if not body and path.suffix == '.h' and proto.setdefault(name, path) != path:
                        hit('8.5')
            if k == 'IntegerLiteral' and not from_macro and canonical(n).startswith('unsigned') and 'u' not in fragment.lower():
                hit('7.2')
            if not from_macro:
                expressions(n, hit, fragment, incomplete)
            for child in c:
                visit(child)

        visit(decl, True)
    for ident, pos in static_objs.items():
        if len(users[ident]) == 1:
            emit('8.9', *pos)
