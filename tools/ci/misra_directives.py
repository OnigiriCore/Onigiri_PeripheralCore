"""Portable-core directive checks. A hit requests review, not a compliance ruling."""
import re
from pathlib import Path


CHECKS = {
    "Dir 1.1": "implementation-defined right shift of a negative signed literal",
    "Dir 1.2": "Clang statement expressions, address-of-label and inline assembly",
    "Dir 4.1": "integer division or remainder by literal zero",
    "Dir 4.2": "assembly without a preceding or same-line source comment",
    "Dir 4.3": "inline assembly mixed with ordinary statements in one block",
    "Dir 4.4": "whole comment resembling a return, assignment or function call",
    "Dir 4.5": "ambiguous O/0 and I/l/1 names in one declaration block",
    "Dir 4.6": "direct basic integer object, parameter, field and return declarations",
    "Dir 4.7": "discarded mcu_hal_status_t call, including void casts",
    "Dir 4.9": "single-line expression macro candidates, excluding generic selection",
    "Dir 4.10": "project headers without canonical outer guard or pragma once",
    "Dir 4.11": "null pointers passed to selected memory or string functions",
    "Dir 4.13": "adjacent duplicate free or fclose on the same variable",
    "Dir 4.14": "direct subscript from an unchecked character input call",
    "Dir 4.15": "floating-point division by literal zero",
    "Dir 5.2": "adjacent repeated C11 or pthread mutex lock on one variable",
}


def _type(node):
    return node.get("type", {}).get("qualType", "")


def _strip(node):
    while node.get("kind") in {"ParenExpr", "ImplicitCastExpr", "CStyleCastExpr", "ConstantExpr"}:
        node = node["inner"][0]
    return node


def _callee(node):
    if node.get("kind") == "CallExpr":
        return _strip(node["inner"][0]).get("referencedDecl", {}).get("name")
    return None


def _zero(node):
    n = _strip(node)
    if n.get("kind") == "UnaryOperator" and n.get("opcode") in {"+", "-"}:
        n = _strip(n["inner"][0])
    return n.get("kind") in {"FloatingLiteral", "IntegerLiteral"} and float(n["value"]) == 0


def _loc(n):
    p = n.get("loc") or n.get("range", {}).get("begin", {})
    return p.get("expansionLoc", p)


def _block(n, hit):
    previous = None
    names = {}
    for child in n.get("inner", ()):
        if child.get("kind") == "DeclStmt":
            for obj in child.get("inner", ()):
                key = obj.get("name")
                if key and obj["kind"] == "VarDecl":
                    normalized = re.sub("[Il]", "1", key.replace("O", "0"))
                    if names.setdefault(normalized, key) != key:
                        hit("4.5", obj)
        call = _strip(child)
        name = _callee(call)
        if name in {"free", "fclose", "mtx_lock", "pthread_mutex_lock"} and len(call["inner"]) == 2:
            arg = _strip(call["inner"][1])
            if arg.get("opcode") == "&":
                arg = _strip(arg["inner"][0])
            ref = arg.get("referencedDecl", {}).get("id")
            if ref and previous == (name, ref):
                hit("4.13" if name in {"free", "fclose"} else "5.2", call)
            previous = name, ref
        else:
            previous = None
        if _type(call) == "mcu_hal_status_t" and call["kind"] == "CallExpr":
            hit("4.7", call)


_BASIC = re.compile(r"^(?:unsigned char|signed char|(?:unsigned |signed )?(?:short|int|long|long long))$")
_ASM = {"GCCAsmStmt", "MSAsmStmt", "FileScopeAsmDecl"}


def _visit(n, parent, raw, hit):
    kind = n.get("kind")
    children = n.get("inner", ())
    op = n.get("opcode")
    if kind == "CompoundStmt":
        _block(n, hit)
    if kind in _ASM or kind in {"StmtExpr", "AddrLabelExpr"}:
        hit("1.2", n)
    if kind in _ASM:
        pos = _loc(n).get("offset", 0)
        surrounding = raw[:pos].splitlines()[-2:] + raw[pos:].splitlines()[:1]
        if not any(c in b" ".join(surrounding) for c in (b"//", b"/*", b"*/")):
            hit("4.2", n)
        if any(c.get("kind") not in _ASM | {"NullStmt"} for c in parent.get("inner", ())):
            hit("4.3", n)
    if kind in {"VarDecl", "FieldDecl", "FunctionDecl", "ParmVarDecl"}:
        decl = re.sub(r"\b(?:const|volatile|restrict)\b", "", _type(n))
        base = re.split(r"[(*\[]", decl)[0].strip()
        main = (kind == "FunctionDecl" and n.get("name") == "main") or (
            kind == "ParmVarDecl" and parent.get("name") == "main")
        if _BASIC.fullmatch(base) and not main and not n.get("isBitfield") and not n.get("isImplicit"):
            hit("4.6", n)
    if op in {"/", "%", "/=", "%="} and len(children) == 2 and _zero(children[1]):
        typ = n.get("computeResultType", n.get("type", {})).get("qualType")
        hit("4.15" if typ in {"float", "double", "long double"} else "4.1", n)
    if op == ">>" and len(children) == 2:
        left = _strip(children[0])
        if (left.get("opcode") == "-" and _strip(left["inner"][0]).get("kind") == "IntegerLiteral"
                and not _zero(left) and _type(children[0]) in {"int", "long", "long long"}):
            hit("1.1", n)
    if kind == "CallExpr":
        name = _callee(n)
        pointer_args = {"memcpy": 2, "memmove": 2, "memcmp": 2, "memset": 1, "strlen": 1, "strcpy": 2}
        if name in pointer_args and any(_zero(arg) for arg in children[1:1 + pointer_args[name]]):
            hit("4.11", n)
    if kind == "ArraySubscriptExpr" and _callee(_strip(children[1])) in {"getc", "getchar", "fgetc"}:
        hit("4.14", n)
    for child in children:
        _visit(child, n, raw, hit)


_TOKENS = re.compile(r'''(?:"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(?P<comment>//[^\n]*|/\*.*?\*/)''', re.S)
_CODE = re.compile(r"(?:return(?:\s+[^;]+)?|[A-Za-z_]\w*\s*(?:=[^;]+|\([^;]*\)))\s*;")


def _lexical(path, raw, emit):
    text = raw.decode("utf-8-sig")

    def mask(match):
        comment = match.group("comment")
        if comment:
            body = comment[2:-2] if comment.startswith("/*") else comment[2:]
            if _CODE.fullmatch(body.strip()):
                emit("Dir 4.4", path, 1 + text.count("\n", 0, match.start()))
        return re.sub("[^\n]", " ", match.group())

    lines = _TOKENS.sub(mask, text).splitlines()
    live = [(i, line.strip()) for i, line in enumerate(lines, 1) if line.strip()]
    if path.endswith(".h") and live:
        first = live[0][1]
        guard = re.fullmatch(r"#\s*ifndef\s+(\w+)", first)
        if not re.fullmatch(r"#\s*pragma\s+once", first):
            matched = guard and len(live) >= 3 and re.fullmatch(
                r"#\s*define\s+" + re.escape(guard[1]) + r"(?:\s+.*)?", live[1][1])
            depth = 0
            for _, line in live[:-1]:
                if re.match(r"#\s*(?:if|ifdef|ifndef)\b", line):
                    depth += 1
                if re.match(r"#\s*endif\b", line):
                    depth -= 1
                if depth < 1:
                    matched = False
            if not matched or depth != 1 or not re.fullmatch(r"#\s*endif", live[-1][1]):
                emit("Dir 4.10", path, live[0][0])
    for number, line in live:
        m = re.match(r"#\s*define\s+\w+\(([^)]*)\)\s*(.+)", line)
        if m and m[1].strip() and not any(x in m[2] for x in ("_Generic", "#", "\\", "{", ";")):
            emit("Dir 4.9", path, number)


def scan(tree, source, root, flags, emit):
    """Scan one active AST and the source spelling of its project declarations."""
    root = Path(root).resolve()
    current = (root / source).resolve()
    files = {current: current.read_bytes()}
    for decl in tree.get("inner", ()):
        loc = _loc(decl)
        if loc.get("file"):
            current = (root / loc["file"]).resolve()
        if decl.get("isImplicit") or not current.is_relative_to(root) or "offset" not in loc:
            continue
        if current not in files:
            files[current] = current.read_bytes()
        raw = files[current]

        def hit(number, node):
            pos = _loc(node)
            if "offset" not in pos:
                return
            if pos.get("file") and (root / pos["file"]).resolve() != current:
                return
            line = raw.count(b"\n", 0, pos["offset"]) + 1
            emit("Dir " + number, current.relative_to(root).as_posix(), line)

        _visit(decl, tree, raw, hit)
    for path, raw in files.items():
        _lexical(path.relative_to(root).as_posix(), raw, emit)
