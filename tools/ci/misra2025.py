"""Independent MISRA C:2025 candidate checks for Clang C11 translation units."""
import argparse
import tempfile
from collections import Counter
import json
import os
from pathlib import Path
import re
import subprocess

if __package__:
    from . import misra_directives, misra_flow, misra_types
    from .misra_catalog import inventory
else:
    import misra_directives, misra_flow, misra_types
    from misra_catalog import inventory

# These are implementation boundaries, not normative rule texts.
CHECKS = {
    "2.6": "Clang unused label diagnostic",
    "2.7": "Clang unused parameter diagnostic",
    "12.2": "negative or excessive constant shift count for native type width",
    "13.6": "Clang-detected side effects in unevaluated sizeof expressions",
    "15.2": "backward goto in the same source file",
    "17.4": "Clang return-path diagnostics",
    "18.8": "Clang variable-length array diagnostic",
    "8.18": "file-scope uninitialized object in a project header",
    "8.19": "external object declaration or function prototype in a C file",
    "11.11": "implicit pointer tests and pointer-to-bool conversions",
    "12.3": "comma operator",
    "13.4": "assignment result in a value context",
    "15.1": "direct goto",
    "15.6": "unbraced selection or loop body",
    "15.7": "else-if chain without terminal else",
    "16.4": "switch without its own default",
    "17.2": "direct recursive call",
    "17.7": "discarded non-void direct expression statement",
    "17.8": "direct write to parameter",
    "18.4": "pointer arithmetic",
    "19.2": "union declaration",
    "19.3": "straight-line local union scalar member read after a different write",
}
DIAGNOSTICS = {
    "unused-label": "2.6", "unused-parameter": "2.7",
    "shift-count-negative": "12.2", "shift-count-overflow": "12.2",
    "unevaluated-expression": "13.6", "return-type": "17.4", "vla": "18.8",
}
ADDITIONAL_WARNINGS = {
    "shadow": "5.3", "uninitialized": "9.1", "sometimes-uninitialized": "9.1",
    "initializer-overrides": "9.4", "sizeof-array-argument": "12.5",
    "unsequenced": "13.2", "return-stack-address": "18.6", "undef": "20.9",
    "invalid-noreturn": "17.9", "cast-qual": "11.8", "implicit-fallthrough": "16.3",
    "comment": "3.1", "unused-local-typedef": "2.3",
}
DIAGNOSTICS.update(ADDITIONAL_WARNINGS)
for warning, rule in ADDITIONAL_WARNINGS.items():
    CHECKS.setdefault(rule, f"Clang -W{warning} diagnostic")
HEADERS = {"stdarg.h": "17.1", "setjmp.h": "21.4", "signal.h": "21.5",
           "tgmath.h": "21.11", "fenv.h": "21.12"}
CHECKS.update({rule: "active direct system include " + h for h, rule in HEADERS.items()})
CHECKS.update({
    "6.2": "named signed int one-bit field",
    "6.3": "bit-field in union",
    "8.10": "external inline function",
    "8.11": "unsized extern array declaration",
    "8.14": "restrict-qualified variable or parameter",
    "16.5": "interior default label",
    "16.6": "switch with fewer than two labels",
    "16.7": "switch on a _Bool variable",
    "18.5": "three-level pointer declaration",
    "18.7": "flexible array field",
    "Dir 4.12": "direct standard allocation calls",
    "Dir 5.3": "direct thrd_create calls",
})


def active_includes(source, root, flags):
    # Read only active preprocessor include events in project files.
    output = subprocess.check_output(["clang", "-std=c11", "-Iinclude", *flags,
                                      "-E", "-dI", str(source)], cwd=root, timeout=120)
    file, lineno = None, 0
    for line in output.decode(errors="replace").splitlines():
        marker = re.match(r'^# (\d+) "([^"]+)"', line)
        if marker:
            lineno = int(marker[1])
            file = (root / marker[2]).resolve()
            continue
        if line.startswith("#include <") and file and file.is_relative_to(root):
            h = line.split("<", 1)[1].split(">", 1)[0]
            if h in HEADERS:
                yield HEADERS[h], file.relative_to(root).as_posix(), lineno
        lineno += 1


LIBRARY = {
    "21.3": "malloc calloc aligned_alloc realloc free",
    "21.6": "fopen fclose fread fwrite printf sprintf snprintf fprintf scanf sscanf fscanf puts getchar putchar",
    "21.7": "atof atoi atol atoll",
    "21.8": "abort exit _Exit quick_exit",
    "21.9": "bsearch qsort",
    "21.10": "clock time difftime mktime asctime ctime gmtime localtime strftime timespec_get",
    "21.21": "system",
    "21.24": "rand srand",
}
CALLS = {f: rule for rule, names in LIBRARY.items() for f in names.split()}
CHECKS.update({k: "direct calls by name: " + v for k, v in LIBRARY.items()})


def inner(n):
    return n.get("inner", [])


def kind(n):
    return n.get("kind")


def ctype(n):
    t = n.get("type", {})
    return t.get("desugaredQualType", t.get("qualType", ""))


def pointer(n):
    t = ctype(n)
    return ("*" in t and not t.endswith("]")) or "(*)" in t


def strip(n):
    while kind(n) in ("ImplicitCastExpr", "ParenExpr"):
        n = inner(n)[0]
    return n


def walk(n, stop=None):
    yield n
    for child in inner(n):
        if kind(child) != stop or stop is None:
            yield from walk(child, stop)


def location(n):
    loc = n.get("loc") or n.get("range", {}).get("begin", {})
    return loc.get("expansionLoc", loc)


def discarded(parent, n):
    k = kind(parent)
    if k == "ForStmt":
        return any(n is strip(inner(parent)[i]) for i in (0, 3, 4))
    if k in ("IfStmt", "WhileStmt", "SwitchStmt"):
        return n is not strip(inner(parent)[0])
    if k in ("LabelStmt", "CaseStmt", "DefaultStmt"):
        return n is strip(inner(parent)[-1])
    return k == "CompoundStmt" or (k == "DoStmt" and n is strip(inner(parent)[0]))


def union_access(block, emit):
    # Deliberately forget state at control flow, alias escapes and unknown writes.
    state = {}
    for stmt in inner(block):
        parts = inner(stmt)
        assignment = kind(stmt) == "BinaryOperator" and stmt.get("opcode") == "="
        if kind(stmt) not in ("DeclStmt", "ReturnStmt") and not assignment:
            state.clear()
            continue
        expr = parts[1] if assignment else stmt
        if any(kind(x) in ("CallExpr", "ConditionalOperator", "CompoundAssignOperator")
               or x.get("opcode") in ("&", "=", "++", "--", ",") for x in walk(expr)):
            state.clear()
            continue
        for node in walk(expr):
            if kind(node) == "MemberExpr" and not node.get("isArrow") and "[" not in ctype(node):
                obj = strip(inner(node)[0]).get("referencedDecl", {}).get("id")
                if obj in state and state[obj] != node["name"]:
                    emit("19.3", node)
        if kind(stmt) == "DeclStmt":
            for var in parts:
                if kind(var) == "VarDecl" and ctype(var).startswith("union ") and inner(var):
                    field = inner(var)[-1].get("field", {}).get("name")
                    if field:
                        state[var["id"]] = field
        elif assignment:
            lhs = strip(parts[0])
            if kind(lhs) == "MemberExpr" and not lhs.get("isArrow"):
                base = strip(inner(lhs)[0])
                ref = base.get("referencedDecl", {})
                if ctype(base).startswith("union ") and ref.get("kind") == "VarDecl":
                    state[ref["id"]] = lhs["name"]
                    continue
            state.clear()


def statements(n, parent, function, emit):
    k, nodes, op = kind(n), inner(n), n.get("opcode")
    if k == "FunctionDecl":
        labels = {x["declId"]: location(x).get("offset") for x in walk(n) if kind(x) == "LabelStmt"}
        for jump in walk(n):
            if kind(jump) == "GotoStmt" and labels.get(jump.get("targetLabelDeclId"), 1 << 60) < location(jump)["offset"]:
                emit("15.2", jump)
    if k == "RecordDecl" and n.get("tagUsed") == "union":
        for field in nodes:
            if field.get("isBitfield"):
                emit("6.3", field)
    if k == "FieldDecl":
        if n.get("isBitfield") and n.get("name") and ctype(n) == "int" and nodes[0].get("value") == "1":
            emit("6.2", n)
        if ctype(n).endswith("[]"):
            emit("18.7", n)
    if k == "VarDecl" and n.get("storageClass") == "extern" and ctype(n).endswith("[]"):
        emit("8.11", n)
    if k == "FunctionDecl" and n.get("inline") and n.get("storageClass") != "static":
        emit("8.10", n)
    if k in ("VarDecl", "ParmVarDecl", "FieldDecl"):
        if re.search(r"\brestrict\b", ctype(n)):
            emit("8.14", n)
        if "***" in ctype(n).replace(" ", ""):
            emit("18.5", n)
    if k == "CompoundStmt":
        union_access(n, emit)
    if k in ("IfStmt", "WhileStmt", "DoStmt", "ForStmt", "SwitchStmt"):
        index = {"DoStmt": 1, "ForStmt": 2}.get(k, 0)
        cond = nodes[index]
        if pointer(cond):
            emit("11.11", cond)
        body = nodes[0] if k == "DoStmt" else nodes[index + 1 if k != "ForStmt" else 4]
        if kind(body) != "CompoundStmt":
            emit("15.6", body)
        if k == "IfStmt" and n.get("hasElse"):
            tail = nodes[-1]
            if kind(tail) not in ("CompoundStmt", "IfStmt"):
                emit("15.6", tail)
            if kind(tail) == "IfStmt" and not tail.get("hasElse"):
                emit("15.7", tail)
        if k == "SwitchStmt":
            labels = [kind(x) for x in walk(body, "SwitchStmt") if kind(x) in ("CaseStmt", "DefaultStmt")]
            if "DefaultStmt" not in labels:
                emit("16.4", n)
            if "DefaultStmt" in labels[1:-1]:
                emit("16.5", n)
            if len(labels) < 2:
                emit("16.6", n)
            if ctype(strip(cond)) == "_Bool":
                emit("16.7", cond)
    if k == "ConditionalOperator" or op in ("!", "&&", "||"):
        for operand in nodes[:1] if k == "ConditionalOperator" else nodes:
            if pointer(operand):
                emit("11.11", operand)
    if n.get("castKind") == "PointerToBoolean":
        emit("11.11", n)
    if k == "GotoStmt":
        emit("15.1", n)
    if op == ",":
        emit("12.3", n)
    if op in ("+", "-", "+=", "-=") and len(nodes) == 2 and any(pointer(x) for x in nodes):
        emit("18.4", n)
    if op in ("=", "++", "--") or k == "CompoundAssignOperator":
        if kind(parent) != "UnaryExprOrTypeTraitExpr" and strip(nodes[0]).get("referencedDecl", {}).get("kind") == "ParmVarDecl":
            emit("17.8", n)
        if op not in ("++", "--") and not discarded(parent, n) and not (kind(parent) == "CStyleCastExpr" and ctype(parent) == "void"):
            emit("13.4", n)
    if k == "CallExpr":
        ref = strip(nodes[0]).get("referencedDecl", {})
        name = ref.get("name") if ref.get("kind") == "FunctionDecl" else None
        if name and name == function:
            emit("17.2", n)
        if name in ("malloc", "calloc", "aligned_alloc", "realloc"):
            emit("Dir 4.12", n)
        if name == "thrd_create":
            emit("Dir 5.3", n)
        if name in CALLS:
            emit(CALLS[name], n)
        if ctype(n) != "void" and discarded(parent, n):
            emit("17.7", n)
    if k == "RecordDecl" and n.get("tagUsed") == "union":
        emit("19.2", n)
    if k == "FunctionDecl" and kind(parent) == "DeclStmt" and n.get("storageClass") != "static":
        emit("8.19", n)
    if k == "VarDecl" and n.get("storageClass") == "extern" and not n.get("init"):
        emit("8.19", n)
    for child in nodes:
        statements(child, parent if k == "ParenExpr" else n, function, emit)


EXTENSIONS = (misra_directives, misra_types, misra_flow)
for extension in EXTENSIONS:
    if set(extension.CHECKS) & set(CHECKS):
        raise ValueError("Duplicate rule in " + extension.__name__)
    CHECKS.update(extension.CHECKS)
CHECKS["8.6"] = "host relocatable link rejects duplicate strong definitions across core units"


def link_units(root, sources):
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["clang", "-std=c11", "-Iinclude", "-fno-common", "-nostdlib",
                        "-r", *map(str, sources), "-o", str(Path(tmp) / "units.o")],
                       cwd=root, check=True, timeout=120)


def analyze(source, root, flags=(), *, extended=False):
    cmd = ["clang", "-std=c11", "-Iinclude", *flags, "-fsyntax-only", "-fno-color-diagnostics",
           "-Werror=unknown-warning-option", "-Werror=implicit-function-declaration", *("-W" + w for w in DIAGNOSTICS),
           "-Xclang", "-ast-dump=json", str(source)]
    result = subprocess.run(cmd, cwd=root, capture_output=True, timeout=120)
    if result.returncode:
        raise ValueError(f"Clang failed on {source}: {result.stderr.decode(errors='replace')}")
    tree = json.loads(result.stdout)
    if kind(tree) != "TranslationUnitDecl":
        raise ValueError("Missing Clang translation unit")
    hits, files = set(active_includes(source, root, flags)), {}
    for line in result.stderr.decode(errors="replace").splitlines():
        warning = re.match(r"^(.+?):(\d+):\d+: warning: .* \[-W([^]]+)\]$", line)
        if warning and warning[3] in DIAGNOSTICS:
            path = (root / warning[1]).resolve()
            if path.is_relative_to(root):
                hits.add((DIAGNOSTICS[warning[3]], path.relative_to(root).as_posix(), int(warning[2])))
    if extended:
        for extension in EXTENSIONS:
            extension.scan(tree, source, root, flags, lambda r, f, n: hits.add((r, str(f), n)))
    current = None
    functions = 0
    for decl in inner(tree):
        loc = location(decl)
        # Clang omits a repeated file name, even on consecutive declarations.
        current = loc.get("file", current)
        if not current or current.startswith("<") or decl.get("isImplicit"):
            continue
        path = (root / current).resolve()
        if not path.is_relative_to(root):
            continue
        file = path.relative_to(root).as_posix()
        if path not in files:
            files[path] = path.read_bytes()

        def emit(rule, node):
            pos = location(node)
            if rule == "8.19" and path.suffix != ".c":
                return
            if pos.get("file") and (root / pos["file"]).resolve() != path:
                return
            offset = pos["offset"]
            if offset >= len(files[path]):
                raise ValueError(f"Invalid source offset in {file}")
            line = files[path].count(b"\n", 0, offset) + 1
            hits.add((rule, file, line))

        k = kind(decl)
        if k == "VarDecl" and path.suffix == ".h" and not decl.get("init") and decl.get("storageClass") != "extern":
            emit("8.18", decl)
        if k == "FunctionDecl":
            if any(kind(x) == "CompoundStmt" for x in inner(decl)):
                functions += int(path == (root / source).resolve())
            elif decl.get("storageClass") != "static":
                emit("8.19", decl)
        statements(decl, tree, decl.get("name") if k == "FunctionDecl" else None, emit)
    if functions == 0:
        raise ValueError(f"No function definitions analyzed in {source}")
    return hits, functions


def enforce(hits):
    if hits:
        raise SystemExit(f"Blocked {len(hits)} MISRA C:2025 candidate locations. Review the report.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path("build/misra2025.json"))
    parser.add_argument("--gate", action="store_true", help="Fail on any candidate after writing evidence")
    args = parser.parse_args()
    args.output.unlink(missing_ok=True)
    compiler = subprocess.check_output(["clang", "--version"], text=True).splitlines()[0]
    root = Path.cwd().resolve()
    sources = sorted(Path("src/core").rglob("*.c"))
    expected = set("adc_math foc_core lan9253_esc pwm_math pwm_unsupported time touch".split())
    missing = expected.difference(p.stem for p in sources if p.parent == Path("src/core"))
    if missing:
        raise ValueError(f"Missing translation units: {sorted(missing)}")
    units, hits = {}, set()
    for source in sources:
        found, functions = analyze(source, root, extended=True)
        units[str(source)] = functions
        hits.update(found)
    link_units(root, sources)
    burst, _ = analyze(Path("src/core/lan9253_esc.c"), root, ("-DMCU_HAL_LAN9253_BURST",), extended=True)
    burst_only = burst - hits
    hits.update(burst)
    profiles = ["host C11", "LAN9253 burst C11"]
    counts = Counter(rule for rule, _, _ in hits)
    catalog, rules = inventory(CHECKS, counts)
    data = dict(edition="MISRA C:2025", status="PARTIAL_REVIEW_REQUIRED",
                commit=os.getenv("GITHUB_SHA"), compiler=compiler, profile="host C11 -Iinclude",
                units=units, checks=rules, guidelines=catalog,
                profiles=profiles,
                gate="BLOCKED" if hits else "NO_AUTOMATED_HITS", disapplied=["15.5"],
                findings=[dict(rule=r, file=f, line=l, burst_only=(r, f, l) in burst_only) for r, f, l in sorted(hits)])
    args.output.parent.mkdir(exist_ok=True, parents=True)
    args.output.write_text(json.dumps(data, indent=2) + "\n")
    totals = Counter(rules[r]["category"] for r, _, _ in hits)
    summary = ["### MISRA C:2025 | Partial review required", "",
               f"{compiler} | Host C11 | {len(units)} units | {sum(units.values())} functions",
               f"{len(hits)} candidate locations across {len(CHECKS)} partial checks.",
               f"Mandatory {totals['Mandatory']}, Required {totals['Required']}, Advisory {totals['Advisory']}.",
               f"201 rules + 22 directives. {len(catalog)-len(rules)-1} manual only. 15.5 disapplied.",
               "See profiles for additional host configurations. No automatic conformance decision.",
               "No target ABI, project-wide proof, or approved deviations.", "",
               "|Rule|Category|Candidates|", "|---|---|---:|"]
    for rule, row in rules.items():
        summary.append(f"|{rule}|{row['category']}|{counts[rule]}|")
    summary.extend(["", "<details><summary>Locations</summary>", ""])
    summary.extend(f"- {r} `{f}:{l}`" for r, f, l in sorted(hits))
    summary.append("\n</details>")
    print("\n".join(summary))
    if "GITHUB_STEP_SUMMARY" in os.environ:
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as out:
            print("\n".join(summary), file=out)


    if args.gate:
        enforce(hits)


if __name__ == "__main__":
    main()
