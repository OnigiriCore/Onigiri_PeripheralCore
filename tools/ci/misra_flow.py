"""Supplementary C11 pattern checks. Neither absence of hits nor a hit is a ruling."""
from pathlib import Path
import re

CHECKS = {
    "13.1": "explicit increments or assignments within initializer lists",
    "13.3": "multiple updates within a single operator expression",
    "13.5": "explicit updates in short-circuit RHS",
    "14.1": "floating increment in for iteration",
    "14.2": "for clauses with missing condition or updates in condition",
    "14.3": "literal if condition",
    "14.4": "arithmetic variable used directly as if or loop condition",
    "15.3": "goto to a label in a disjoint or deeper compound statement",
    "15.4": "multiple loop-level break statements",
    "16.1": "noncompound switch or statement before first label",
    "16.2": "case/default within inner compound statement",
    "17.5": "undersized direct array argument to fixed array parameter",
    "17.10": "C11 noreturn on nonvoid function",
    "17.11": "ordinary function ending in an empty infinite loop",
    "17.12": "function designator decay outside direct calls",
    "18.1": "constant subscript beyond a fixed array",
    "18.2": "subtraction of distinct direct array bases",
    "18.3": "ordered comparison of distinct direct array bases",
    "18.9": "array decay from returned structure member",
    "18.10": "pointer to array with a variable dimension",
    "19.1": "memcpy on identical direct arrays with positive literal size",
    "20.1": "include after source token",
    "20.2": "forbidden characters in literal include",
    "20.3": "empty or malformed literal include",
    "20.4": "C11 keyword macro",
    "20.5": "undef directives",
    "20.6": "directive within local function macro invocation",
    "20.7": "bare parameter adjacent to arithmetic operator",
    "20.8": "simple integer condition outside 0 and 1",
    "20.10": "macro stringification or token pasting",
    "20.11": "stringification immediately before pasting",
    "20.12": "mixed paste and ordinary substitution with a local macro argument",
    "20.13": "unknown directive keyword",
    "20.14": "conditional nesting in one physical file",
    "20.15": "double underscore or underscore-uppercase macros",
    "21.13": "negative ctype argument below -1 in host model",
    "21.14": "memcmp on string literals",
    "21.15": "different primitive array types in direct byte copy or comparison",
    "21.16": "memcmp on arrays of floating values",
    "21.17": "strcpy of string literal exceeding fixed char array",
    "21.18": "constant byte count exceeding fixed character array",
    "21.19": "direct write through library-returned pointer",
    "21.25": "explicit non-sequential standard memory order in atomic invocation",
    "22.1": "direct discarded allocation result",
    "22.2": "free on automatic array",
    "22.5": "direct FILE pointer dereference",
    "23.1": "literal generic selection outside macro",
    "23.2": "updates in literal generic controlling expression",
    "23.3": "default-only generic selection",
    "23.8": "interior generic default",
}

KEYWORDS = set("""auto break case char const continue default do double else enum extern
float for goto if inline int long register restrict return short signed sizeof static
struct switch typedef union unsigned void volatile while _Alignas _Alignof _Atomic
_Bool _Complex _Generic _Imaginary _Noreturn _Static_assert _Thread_local""".split())
DIRECTIVES = set("include if ifdef ifndef else elif endif define undef error line pragma".split())
CTYPE = set("isalnum isalpha isblank iscntrl isdigit isgraph islower isprint ispunct isspace isupper isxdigit tolower toupper".split())
TOKEN = re.compile(r'''^[ \t]*\#[ \t]*include[ \t]*<[^>\n]*>|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*' ''', re.S | re.X | re.M)


def lines(text):
    # Leave line numbers intact while removing comments, including multi-line ones.
    def strip(m):
        token = m.group()
        return (' ' + '\n' * token.count('\n')) if token.startswith('/') else token
    text = TOKEN.sub(strip, text)
    start, pending = 1, ""
    for i, line in enumerate(text.splitlines(), 1):
        if line.endswith("\\"):
            pending += line[:-1]
            continue
        yield start, (pending + line).strip()
        pending, start = "", i + 1


def directives(text, emit):
    stack, code, macros, funcs, mixed, depth = [], False, set(), set(), {}, 0
    for line, raw in lines(text):
        s = raw if raw.startswith("#include") else TOKEN.sub(' ', raw)
        if not raw.startswith('#'):
            code |= bool(raw)
            for m in re.finditer(r'\b(\w+)\s*\(([^()]*)\)', s):
                name = m[1]
                args = [v.strip() for v in m[2].split(',')]
                if any(i < len(args) and args[i] in macros for i in mixed.get(name, ())):
                    emit("20.12", line)
                if name.startswith('atomic_') and re.search(r'\bmemory_order_(relaxed|consume|acquire|release|acq_rel)\b', m[2]):
                    emit("21.25", line)
            if depth:
                depth = max(0, depth + s.count('(') - s.count(')'))
            else:
                m = re.search(r'\b(\w+)\s*\([^)]*$', s)
                if m and m[1] in funcs:
                    depth = 1
            continue
        if depth:
            emit("20.6", line)
        directive = raw[1:].lstrip()
        if not directive:
            continue
        match = re.match(r'(\w+)\s*(.*)', directive)
        if not match or match[1] not in DIRECTIVES:
            emit("20.13", line)
            continue
        tag, arg = match.groups()
        if tag == 'include':
            if code:
                emit("20.1", line)
            literal = re.fullmatch(r'<([^>]+)>|"([^"]+)"', arg)
            if not literal:
                if not arg or arg[0] in '<"':
                    emit("20.3", line)
            elif re.search(r"""['"\\]|/[/*]""", literal[1] or literal[2]):
                emit("20.2", line)
        if tag in ('if', 'ifdef', 'ifndef'):
            stack.append(line)
        if tag in ('else', 'elif', 'endif'):
            if not stack:
                emit("20.14", line)
            elif tag == 'endif':
                stack.pop()
        if tag in ('if', 'elif') and re.fullmatch(r'-?[0-9]+[ULul]*', arg):
            if int(arg.rstrip('ULul')) not in (0, 1):
                emit("20.8", line)
        if tag not in ('define', 'undef'):
            continue
        name = re.match(r'\w+', arg)
        if not name:
            continue
        name = name[0]
        if re.match(r'_[A-Z_]', name):
            emit("20.15", line)
        if tag == "undef":
            emit("20.5", line)
            macros.discard(name)
            funcs.discard(name)
            mixed.pop(name, None)
            continue
        if name in KEYWORDS:
            emit("20.4", line)
        macros.add(name)
        body = TOKEN.sub(' ', arg[len(name):])
        param = re.match(r'\(([^)]*)\)', body)
        if '##' in body or (param and '#' in body):
            emit("20.10", line)
        if param:
            funcs.add(name)
            body = body[param.end():]
            mixed[name] = []
            for i, p in enumerate(param[1].split(',')):
                p = p.strip()
                if not p.isidentifier():
                    continue
                token = r'\b' + p + r'\b'
                if re.search(r'(?<!#)#\s*' + token + r'\s*##', body):
                    emit("20.11", line)
                modes = set()
                for m in re.finditer(token, body):
                    l, r = body[:m.start()].rstrip(), body[m.end():].lstrip()
                    op = l.endswith('#') or r.startswith('##')
                    modes.add(op)
                    if not op and (re.search(r'[+*/%|-]$', l) or re.match(r'[+*/%|-]', r)):
                        emit("20.7", line)
                if len(modes) > 1:
                    mixed[name].append(i)
    for line in stack:
        emit("20.14", line)


def kids(n):
    return n.get('inner', ())


def kind(n):
    return n.get('kind')


def typ(n):
    t = n.get('type', {})
    return t.get('desugaredQualType', t.get('qualType', ''))


def clean(n):
    while kind(n) in ('ImplicitCastExpr', 'ParenExpr', 'ConstantExpr') and kids(n):
        n = kids(n)[0]
    return n


def descend(n, skip=()):
    yield n
    for c in kids(n):
        if kind(c) not in skip:
            yield from descend(c, skip)


def number(n):
    n = clean(n)
    if kind(n) == 'IntegerLiteral':
        return int(n['value'])
    if n.get('opcode') == '-' and len(kids(n)) == 1 and kind(clean(kids(n)[0])) == 'IntegerLiteral':
        return -int(clean(kids(n)[0])['value'])


def array(n):
    n = clean(n)
    match = re.fullmatch(r'(.*?)\s*\[(\d+)\]', typ(n))
    if not match:
        return '', 0, None
    return re.sub(r'\b(const|volatile)\s+', '', match[1]), int(match[2]), n.get('referencedDecl', {}).get('id')


def updates(n):
    return sum(c.get('opcode') in ('++', '--', '=') or kind(c) == 'CompoundAssignOperator'
               for c in descend(n, ('UnaryExprOrTypeTraitExpr',)))


def call_name(n):
    if kind(n) == 'CallExpr':
        return clean(kids(n)[0]).get('referencedDecl', {}).get('name')


LOOPS = ('ForStmt', 'DoStmt', 'WhileStmt')
FLOAT = ('float', 'double', 'long double')
CHARS = ('char', 'unsigned char', 'signed char')


def check_call(n, parent, emit, arrays, params):
    name = call_name(n)
    args = kids(n)[1:]
    ref = clean(kids(n)[0]).get('referencedDecl', {})
    for i, size in params.get(ref.get('id'), {}).items():
        if i < len(args) and 0 < array(args[i])[1] < size:
            emit("17.5", n)
    if not args:
        return
    a = array(args[0])
    if name in CTYPE and (number(args[0]) or 0) < -1:
        emit("21.13", n)
    if name == 'free' and a[2] in arrays:
        emit("22.2", n)
    if name in ('malloc', 'calloc', 'aligned_alloc') and kind(parent) == 'CompoundStmt':
        emit("22.1", n)
    if len(args) < 2:
        return
    b = array(args[1])
    if (name == 'strcpy' and a[0] in CHARS and kind(clean(args[1])) == 'StringLiteral'
            and b[1] > a[1]):
        emit("21.17", n)
    if name not in ('memset', 'memcpy', 'memmove', 'memcmp') or len(args) != 3:
        return
    length = number(args[2])
    if length is not None and any(x[0] in CHARS and length > x[1]
                                  for x in ([a] if name == 'memset' else [a, b])):
        emit("21.18", n)
    if name == 'memset':
        return
    if name == 'memcpy' and a[2] and a[2] == b[2] and (length or 0) > 0:
        emit("19.1", n)
    if name == 'memcmp':
        if all(kind(clean(x)) == 'StringLiteral' for x in args[:2]):
            emit("21.14", n)
        if a[0] in FLOAT or b[0] in FLOAT:
            emit("21.16", n)
    numeric = CHARS + FLOAT + ('int', 'unsigned int', 'short', 'unsigned short', 'long', 'unsigned long')
    if a[0] in numeric and b[0] in numeric and a[0] != b[0]:
        emit("21.15", n)


def scan(tree, source, root, flags, emit):
    root = Path(root).resolve()
    current = None
    params = {}
    files = {}

    def contents(p):
        if p not in files:
            data = files[p] = p.read_bytes()
            lexical_extra(data.decode(errors="replace"), lambda r, line: emit(r, p.relative_to(root).as_posix(), line))
            directives(data.decode(errors="replace"), lambda r, line: emit(r, p.relative_to(root).as_posix(), line))
        return files[p]

    contents((root / source).resolve())
    for decl in kids(tree):
        loc = decl.get('loc', {})
        loc = loc.get('expansionLoc', loc)
        current = loc.get('file', current)
        if not current or current.startswith('<') or decl.get('isImplicit'):
            continue
        p = (root / current).resolve()
        if not p.is_relative_to(root):
            continue
        data = contents(p)
        if kind(decl) == 'FunctionDecl':
            sizes = {}
            for i, parm in enumerate(x for x in kids(decl) if kind(x) == 'ParmVarDecl'):
                start = parm.get('range', {}).get('begin', {}).get('offset')
                end = parm.get('range', {}).get('end', {}).get('offset')
                if start is not None and end is not None:
                    m = re.search(rb'\[\s*(?:static\s+)?([0-9]+)\s*\]', data[start:end+1])
                    if m:
                        sizes[i] = int(m[1])
            if sizes:
                params[decl['id']] = sizes

        def report(rule, n):
            start = n.get('range', {}).get('begin', {})
            pos = start.get('expansionLoc', start)
            if 'offset' not in pos or ('file' in pos and (root / pos['file']).resolve() != p):
                return
            emit(rule, p.relative_to(root).as_posix(), data.count(b'\n', 0, pos['offset']) + 1)

        analyze_decl(decl, report, params)


def analyze_decl(decl, emit, params):
    arrays, labels, jumps = set(), {}, []

    def visit(n, parent, blocks):
        k = kind(n)
        op = n.get('opcode')
        c = kids(n)
        if k == 'CompoundStmt':
            sequence(n, emit)
            blocks = blocks + (n.get('id'),)
        if k == 'LabelStmt':
            labels[n.get('declId')] = blocks
        if k == 'GotoStmt':
            jumps.append((n, blocks))
        if k == 'ReturnStmt' and c and call_name(clean(c[0])) in CONVERSIONS:
            emit("22.9", n)
        if k == 'VarDecl' and n.get('type', {}).get('qualType') in THREAD_TYPES and (
                n.get('tls') or (kind(decl) == 'FunctionDecl' and not n.get('storageClass'))):
            emit("22.13", n)
        if op == '=' and c[0].get('type', {}).get('qualType') in THREAD_TYPES:
            emit("22.12", n)
        if k == 'InitListExpr' and updates(n):
            emit("13.1", n)
        if k in ('BinaryOperator', 'CompoundAssignOperator'):
            if updates(n) > 1 and any(x.get('opcode') in ('++', '--') for x in descend(n)):
                emit("13.3", n)
            if op in ('&&', '||') and updates(c[1]):
                emit("13.5", n)
            if op in ('-', '>', '>=', '<', '<='):
                a, b = (array(x)[2] for x in c)
                if a and b and a != b:
                    emit("18.2" if op == '-' else "18.3", n)
            if op == '=' and clean(c[0]).get('opcode') == '*':
                if call_name(clean(kids(clean(c[0]))[0])) in ('getenv', 'setlocale', 'strerror'):
                    emit("21.19", n)
        if k in LOOPS or k == 'IfStmt':
            cond = clean(c[2] if k == 'ForStmt' else c[-1] if k == 'DoStmt' else c[0])
            if k == 'IfStmt' and number(cond) is not None:
                emit("14.3", n)
            if kind(cond) in ('DeclRefExpr', 'MemberExpr') and typ(cond) in (
                    FLOAT + CHARS + ('short', 'int', 'unsigned int', 'unsigned short', 'long', 'unsigned long')):
                emit("14.4", cond)
            if k == 'ForStmt':
                if any(x.get('opcode') in ('++', '--') and typ(x) in FLOAT for x in descend(c[3])):
                    emit("14.1", n)
                if (not kind(cond) and (kind(c[0]) or kind(c[3]))) or updates(cond):
                    emit("14.2", n)
            if k in LOOPS:
                body = c[0] if k == 'DoStmt' else c[-1]
                if kind(body) == 'CompoundStmt' and sum(kind(x) == 'BreakStmt' for x in
                                                         descend(body, LOOPS + ('SwitchStmt',))) > 1:
                    emit("15.4", n)
        if k == 'SwitchStmt':
            body = c[-1]
            if (kind(body) != 'CompoundStmt' or not kids(body)
                    or kind(kids(body)[0]) not in ('CaseStmt', 'DefaultStmt')):
                emit("16.1", n)
            for child in kids(body):
                if kind(child) == 'SwitchStmt':
                    continue
                for sub in descend(child, ('SwitchStmt',)):
                    if kind(sub) == 'CompoundStmt' and any(kind(x) in ('CaseStmt', 'DefaultStmt')
                                                            for x in descend(sub, ('SwitchStmt',))):
                        emit("16.2", sub)
        if k == 'FunctionDecl':
            noreturn = any(kind(x) in ('C11NoReturnAttr', 'NoReturnAttr') for x in c)
            if noreturn and not typ(n).startswith('void ('):
                emit("17.10", n)
            for body in c:
                if kind(body) != 'CompoundStmt' or not kids(body) or noreturn:
                    continue
                last = kids(body)[-1]
                if (kind(last) == 'ForStmt' and not any(kind(x) for x in kids(last)[:4])
                        and kind(kids(last)[-1]) == 'CompoundStmt' and not kids(kids(last)[-1])
                        and not any(kind(x) == 'ReturnStmt' for x in descend(body))):
                    emit("17.11", n)
        if k == 'ImplicitCastExpr':
            if n.get('castKind') == 'FunctionToPointerDecay' and not (
                    kind(parent) == 'CallExpr' and kids(parent)[0] is n):
                emit("17.12", n)
            if n.get('castKind') == 'ArrayToPointerDecay':
                # Clang can materialize the temporary between the member and call.
                base = c[0]
                member = False
                while kids(base):
                    if kind(base) == 'MemberExpr' and not base.get('isArrow'):
                        member = True
                    elif kind(base) not in ('ImplicitCastExpr', 'ParenExpr', 'MaterializeTemporaryExpr',
                                           'ExprWithCleanups', 'CXXBindTemporaryExpr'):
                        break
                    base = kids(base)[0]
                if member and kind(base) == 'CallExpr':
                    emit("18.9", n)
        if k == 'ArraySubscriptExpr':
            extent = array(c[0])[1]
            index = number(c[1])
            if extent and index is not None and (index < 0 or index > extent or
                                                 (index == extent and parent.get('opcode') != '&')):
                emit("18.1", n)
        if k in ('VarDecl', 'ParmVarDecl', 'TypedefDecl'):
            if re.search(r'\(\s*\*\s*\)\s*\[\s*[A-Za-z_]\w*\s*\]', typ(n)):
                emit("18.10", n)
            if k == 'VarDecl' and kind(decl) == 'FunctionDecl' and not n.get('storageClass') and array(n)[1]:
                arrays.add(n['id'])
        if k == 'CallExpr':
            check_call(n, parent, emit, arrays, params)
        if k == 'UnaryOperator' and op == '*' and re.fullmatch(r'(?:const )?FILE\s*\*', clean(c[0]).get('type', {}).get('qualType', '')):
            emit("22.5", n)
        if k == 'GenericSelectionExpr':
            if not n.get('range', {}).get('begin', {}).get('expansionLoc'):
                emit("23.1", n)
                if updates(c[0]):
                    emit("23.2", n)
            if kind(clean(c[0])) == 'CharacterLiteral' or clean(c[0]).get('opcode') in ('==', '!=', '!', '&&', '||', '>', '<', '>=', '<='):
                emit("23.6", n)
            if (typ(c[0]).endswith(' *') and any(x.get('associationKind') == 'default' and x.get('selected') for x in c)
                    and any(x.get('associationKind') == 'case' and kids(x) and typ(kids(x)[0]) == 'void *' for x in c)):
                emit("23.5", n)
            assoc = [x.get('associationKind') for x in c if x.get('associationKind')]
            if assoc == ['default']:
                emit("23.3", n)
            if 'default' in assoc[1:-1]:
                emit("23.8", n)
        for child in c:
            visit(child, n, blocks)
    visit(decl, {}, ())
    for jump, blocks in jumps:
        target = labels.get(jump.get('targetLabelDeclId'))
        if target and target != blocks[:len(target)]:
            emit("15.3", jump)

CHECKS.update({
    "17.3": "Clang C11 implicit-function-declaration hard failure before report generation",
    "17.13": "direct const or volatile qualification of a visible function typedef",
    "21.20": "use after a repeated library buffer call in the same block",
    "21.22": "boolean literal to selected tgmath macros",
    "21.23": "mixed float and double literals in selected tgmath macros",
    "21.26": "timedlock after plain mutex initialization in the same block",
    "22.3": "literal duplicate file names with conflicting modes in one block",
    "22.4": "direct output to local read-only stream",
    "22.6": "direct stream use after fclose",
    "22.7": "EOF compared with a character variable",
    "22.8": "nonzero errno assignment before direct conversion call",
    "22.9": "direct unchecked conversion result returned",
    "22.10": "errno check immediately after strlen",
    "22.11": "repeated direct thread handle completion in one block",
    "22.12": "direct assignment to standard thread handles",
    "22.13": "local automatic or thread storage of thread objects",
    "22.14": "use after direct mutex destruction",
    "22.15": "destroy while locally locked",
    "22.16": "direct unconditional mutex lock followed by immediate return",
    "22.17": "consecutive unlock on same object",
    "22.18": "consecutive locks after plain mutex initialization",
    "22.19": "same local condition and two mutex identities",
    "22.20": "key use after explicit deletion",
    "23.4": "qualified scalar or array association in literal generic selection",
    "23.5": "default chosen despite listed void pointer for direct object pointer",
    "23.6": "comparison, logical or character literal as generic control",
    "23.7": "single controlling use of macro parameter with no evaluated use",
})
THREAD_TYPES = ('thrd_t', 'mtx_t', 'cnd_t', 'tss_t')
CONVERSIONS = set('strtol strtoul strtoll strtoull strtof strtod strtold strtoimax strtoumax'.split())
BUFFERS = set('asctime ctime gmtime localtime localeconv getenv setlocale strerror'.split())


def lexical_extra(text, emit):
    ctype_names, typedefs = set(), set()
    math = False
    previous = ""
    for lineno, raw in lines(text):
        s = raw if raw.startswith("#include") else TOKEN.sub(' ', raw)
        if not s.strip():
            continue
        if re.match(r'#\s*include\s*<tgmath\.h>', s):
            math = True
        if math:
            for m in re.finditer(r'\b(pow|atan2|fmax|fmin|hypot|sin|cos|sqrt)\s*\(([^()]*)\)', s):
                args = [x.strip() for x in m[2].split(',')]
                if any(x in ('true', 'false') for x in args):
                    emit("21.22", lineno)
                if len(args) == 2 and all(re.fullmatch(r'\d+\.\d+[fF]?', x) for x in args):
                    if args[0].lower().endswith('f') != args[1].lower().endswith('f'):
                        emit("21.23", lineno)
        if re.search(r'\b_Generic\s*\(', s):
            if re.search(r',\s*(?:(?:const|volatile|_Atomic)\s+\w+|\w+\s*\[\d*\])\s*:', s):
                emit("23.4", lineno)
            m = re.match(r'#\s*define\s+\w+\((\w+)\)\s+(_Generic\s*\(\s*\(*\s*\1\s*\)*\s*,.*)', s)
            if m and len(re.findall(r'\b' + m[1] + r'\b', m[2])) == 1:
                emit("23.7", lineno)
        if s.startswith('#'):
            continue
        typedefs.update(re.findall(r'\btypedef\s+\w+\s+(\w+)\s*\(', s))
        if any(t in typedefs for t in re.findall(r'\b(?:const|volatile)\s+(\w+)\b', s)):
            emit("17.13", lineno)
        ctype_names.update(re.findall(r'\bchar\s+(\w+)\b', s))
        if any(t in ctype_names for t in re.findall(r'\b(\w+)\s*[!=]=\s*EOF\b', s)):
            emit("22.7", lineno)
        if 'errno' in s or any(t in s for t in CONVERSIONS):
            for part in s.split(';'):
                if not part.strip():
                    continue
                if (re.search(r'\berrno\s*=\s*[1-9]\d*\s*$', previous)
                        and any(x in CONVERSIONS for x in re.findall(r'\b(\w+)\s*\(', part))):
                    emit("22.8", lineno)
                if re.search(r'\bstrlen\s*\([^()]*\)\s*$', previous) and re.search(r'\berrno\s*[!=]=', part):
                    emit("22.10", lineno)
                previous = part
        else:
            previous = s.rstrip(';')


def var(n):
    n = clean(n)
    if n.get('opcode') == '&':
        n = clean(kids(n)[0])
    return n.get('referencedDecl', {}).get('id')


def sequence(block, emit):
    """Conservative local automata. Abandon facts at branch or unknown operations."""
    facts = {}
    prev = None
    for stmt in kids(block):
        result = None
        call = stmt
        if kind(stmt) == 'DeclStmt' and len(kids(stmt)) == 1 and kids(kids(stmt)[0]):
            result = kids(stmt)[0].get('id')
            call = kids(kids(stmt)[0])[-1]
        elif stmt.get('opcode') == '=':
            result = var(kids(stmt)[0])
            call = kids(stmt)[1]
        elif kind(stmt) == 'CStyleCastExpr' and typ(stmt) == 'void':
            call = kids(stmt)[0]
        elif kind(stmt) == 'ReturnStmt':
            if prev and prev[0] == 'mtx_lock':
                emit("22.16", stmt)
        for node in descend(call):
            if kind(node) == 'DeclRefExpr' and facts.get(var(node)) == 'expired':
                emit("21.20", node)
        if result:
            facts.pop(result, None)
        call = clean(call)
        name = call_name(call)
        args = kids(call)[1:]
        if not args or not name:
            facts.clear()
            prev = None
            continue
        key = var(args[0])
        if name in BUFFERS:
            for i, value in list(facts.items()):
                if value == ('buffer', name):
                    facts[i] = 'expired'
            if result:
                facts[result] = ('buffer', name)
        elif name == 'fopen' and result and len(args) == 2:
            path, mode = (clean(x).get('value') for x in args)
            if path and mode:
                mode = mode.strip('"')
                read = mode in ('r', 'rb')
                if any(isinstance(x, tuple) and x[:2] == ('file', path) and x[2] != read for x in facts.values()):
                    emit("22.3", call)
                facts[result] = ('file', path, read)
        elif name in ('fclose', 'fprintf', 'fgetc', 'fputs', 'fputc', 'fwrite', 'fread'):
            fd = var(args[-1]) if name in ('fputs', 'fputc', 'fwrite', 'fread') else key
            status = facts.get(fd)
            if status == 'closed':
                emit("22.6", call)
            if name in ('fprintf', 'fputs', 'fputc', 'fwrite') and isinstance(status, tuple) and status[0] == 'file' and status[2]:
                emit("22.4", call)
            if fd and name == 'fclose':
                facts[fd] = 'closed'
        elif name in ('thrd_join', 'thrd_detach') and key:
            if facts.get(key) == 'finished':
                emit("22.11", call)
            facts[key] = 'finished'
        elif name == 'mtx_init' and key and len(args) == 2:
            if clean(args[1]).get('referencedDecl', {}).get('name') == 'mtx_plain':
                facts[key] = 'plain'
            else:
                facts.pop(key, None)
        elif name in ('mtx_lock', 'mtx_timedlock', 'mtx_unlock', 'mtx_destroy') and key:
            if facts.get(key) == 'destroyed':
                emit("22.14", call)
            if name == 'mtx_timedlock' and facts.get(key) == 'plain':
                emit("21.26", call)
            if name == 'mtx_lock' and prev == ('mtx_lock', key) and facts.get(key) == 'plain':
                emit("22.18", call)
            if name == 'mtx_unlock' and prev == ('mtx_unlock', key):
                emit("22.17", call)
            if name == 'mtx_destroy':
                if prev == ('mtx_lock', key):
                    emit("22.15", call)
                facts[key] = 'destroyed'
        elif name in ('cnd_wait', 'cnd_timedwait') and key and len(args) >= 2 and var(args[1]):
            if key in facts and facts[key] != var(args[1]):
                emit("22.19", call)
            facts[key] = var(args[1])
        elif name == 'tss_delete' and key:
            facts[key] = 'deleted'
        elif name in ('tss_get', 'tss_set') and key:
            if facts.get(key) == 'deleted':
                emit("22.20", call)
        else:
            facts.clear()
        prev = (name, key)
