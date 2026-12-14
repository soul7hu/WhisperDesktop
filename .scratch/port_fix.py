#!/usr/bin/env python3
"""
HISTORICAL — the target of this script no longer exists.

Faithful port of scripts/fix-test-source.ps1, the 27-regex repair step that the
old workflow ran after applying patches/01..04. It is kept because it is the
evidence behind AUDIT-FINDINGS.md: running it against master+patches reproduced
the CI tree and proved that the two "P0" defects were false positives.

That script and the copy step it fed were removed in this branch: the patches
now carry the branch's complete source directly, so nothing needs repairing
after they apply. See .scratch/regen_patches.py for what replaced this.

Parses the .ps1 itself: Replace-Once (literal, exactly one match) and
Replace-RegexOnce (regex, exactly one match). Handles:
  $nl            -> newline
  $pattern = '..'/'(?..)..'   (single-quoted with \r?\n etc, PS escape rules)
  $rep = '..' + $nl + '..'    (concatenation)
  $rep = @'..'@               (literal here-string, NO interpolation)
  $var = 'path'               (for $header / $ui)
"""
import re, io, os, sys

ROOT = sys.argv[1]
SCRIPT = "scripts/fix-test-source.ps1"
NL = "\n"
src = io.open(SCRIPT, encoding="utf-8-sig").read()

# --- pull out $var = 'literal' assignments used for paths -------------------
path_vars = {}
for m in re.finditer(r"^\$(\w+)\s*=\s*'([^']+)'\s*$", src, re.MULTILINE):
    path_vars[m.group(1)] = m.group(2)

def unescape_single(s):
    """PowerShell single-quoted string: '' is a literal quote; no other escapes.
    The script writes \r?\n etc. inside regexes, which are regex escapes — keep."""
    return s.replace("''", "'")

def psk_literal_to_regex(s):
    """A single-quoted PS string used as a .NET regex. Python's re is close enough
    for the constructs used here ((?m), (?s), \\r?\\n, \\[ , \\., \\], \\t, backrefs)."""
    return s

# --- tokenise: each Replace-* call, with the $rep built just before it -------
# Build a list of (kind, target, payload) by walking the file linearly.
statements = []
lines = src.splitlines()
i = 0
pending_pattern = None
pending_rep = None

def eval_concat(expr):
    """Quote-aware evaluation of a PS concatenation: 'a' + $nl + 'b'  or  @'...'@"""
    expr = expr.strip()
    if expr.startswith("@'"):
        body = expr[2:]
        body = body[1:] if body.startswith("\n") else body   # here-string drops the first newline
        for term in ("\n'@", "'@"):
            k = body.rfind(term)
            if k != -1:
                return body[:k]
        return body
    parts, i = [], 0
    while i < len(expr):
        ch = expr[i]
        if ch == "'":                       # single-quoted literal, '' escapes a quote
            j = i + 1; out = []
            while j < len(expr):
                if expr[j] == "'":
                    if j + 1 < len(expr) and expr[j+1] == "'":
                        out.append("'"); j += 2; continue
                    break
                out.append(expr[j]); j += 1
            parts.append(unescape_single("".join(out))); i = j + 1; continue
        if expr.startswith("$nl", i):       parts.append(NL); i += 3; continue
        i += 1                              # '+', whitespace, newlines: skip
    return "".join(parts)

buf = src
# Normalise: collapse "`r?`n" style already fine. Walk line by line, tracking
# $pattern / $rep assignments that span multiple physical lines.
idx = 0
cur_pat = None
cur_rep = None
results = []

while idx < len(buf):
    # $pattern = '...'   (single line, single-quoted)
    m = re.compile(r"\$pattern\s*=\s*'((?:[^']|'')*)'\s*\r?\n").match(buf, idx)
    if m:
        cur_pat = psk_literal_to_regex(unescape_single(m.group(1)))
        idx = m.end(); continue

    # $rep = @' ... '@   (here-string)
    if buf.startswith("$rep = @'", idx):
        start = idx + len("$rep = @'")
        end = buf.find("\n'@", start)
        cur_rep = buf[start:end]            # literal, strips the leading newline? PS keeps it
        idx = end + len("\n'@"); continue

    # $rep = '...' + $nl + '...'   (spans lines while a trailing '+' continues)
    m = re.compile(r"\$rep\s*=\s*").match(buf, idx)
    if m:
        j = m.end(); end = j
        while True:
            eol = buf.find("\n", end)
            if eol == -1:
                eol = len(buf)
            line = buf[j:eol]
            # continue while the accumulated expression ends with a '+'
            if line.rstrip().endswith("+"):
                end = eol + 1
                continue
            end = eol
            break
        expr = buf[j:end]
        cur_rep = eval_concat(expr)
        idx = end; continue

    # Replace-Once 'path' 'old' 'new'
    m = re.compile(r"Replace-Once\s+('(?:[^']|'')*'|\$\w+)\s+'((?:[^']|'')*)'\s+'((?:[^']|'')*)'").match(buf, idx)
    if m:
        tgt = m.group(1)
        if tgt.startswith("'"):
            tgt = unescape_single(tgt[1:-1])
        else:
            tgt = path_vars.get(tgt[1:], tgt)
        results.append(("lit", tgt, unescape_single(m.group(2)), unescape_single(m.group(3))))
        idx = m.end(); continue

    # Replace-RegexOnce <target> $pattern $rep  (or literal pattern)
    m = re.compile(r"Replace-RegexOnce\s+('(?:[^']|'')*'|\$\w+)\s+(\$pattern|'((?:[^']|'')*)')\s+(\$rep|'(?:[^']|'')*')").match(buf, idx)
    if m:
        tgt = m.group(1)
        if tgt.startswith("'"):
            tgt = unescape_single(tgt[1:-1])
        else:
            tgt = path_vars.get(tgt[1:], tgt)
        pat = cur_pat if m.group(2) == "$pattern" else unescape_single(m.group(3))
        rep = cur_rep if m.group(4) == "$rep" else unescape_single(m.group(4)[1:-1])
        results.append(("rx", tgt, pat, rep))
        idx = m.end(); continue

    idx += 1

# --- raw $content.Replace('#include <limits>', ... '#include <new>') block -----
mraw = re.search(
    r"\$path\s*=\s*Join-Path\s+\$SourceRoot\s+'([^']+)'\s*\n"
    r"\$content\s*=\s*\[IO\.File\]::ReadAllText\(\$path\)\s*\n"
    r"\$content\s*=\s*\$content\.Replace\('([^']*)',\s*'([^']*)'\s*\+\s*\$nl\s*\+\s*'([^']*)'\)",
    src, re.MULTILINE)
if mraw:
    results.append(("raw", mraw.group(1),
                    mraw.group(2),
                    mraw.group(3) + NL + mraw.group(4)))

print(f"parsed {len(results)} replacements from {SCRIPT}\n")

ok = fail = 0
for kind, rel, a, b in results:
    path = os.path.join(ROOT, rel)
    if not os.path.exists(path):
        print(f"  [MISSING FILE] {rel}"); fail += 1; continue
    c = io.open(path, encoding="utf-8-sig", newline="").read()
    if kind == "raw":
        n = c.count(a)
        if n < 1:
            print(f"  [FAIL n=0] raw  {rel}: {a!r}"); fail += 1; continue
        io.open(path, "w", encoding="utf-8", newline="").write(c.replace(a, b, 1)); ok += 1; continue
    if kind == "lit":
        n = c.count(a)
        if n != 1:
            print(f"  [FAIL n={n}] lit  {rel}: {a[:60]!r}"); fail += 1; continue
        io.open(path, "w", encoding="utf-8", newline="").write(c.replace(a, b, 1)); ok += 1
    else:
        ms = list(re.finditer(a, c))
        if len(ms) != 1:
            print(f"  [FAIL n={len(ms)}] rx   {rel}: {a[:70]!r}"); fail += 1; continue
        m = ms[0]
        # .NET replacement strings use $1/$2 for groups; Python uses \1/\2.
        pyrep = re.sub(r"\$(\d+)", r"\\\1", b)
        pyrep = pyrep.replace("$$", "$")
        try:
            out = c[:m.start()] + m.expand(pyrep) + c[m.end():]
        except re.error as e:
            print(f"  [FAIL expand] {rel}: {e}"); fail += 1; continue
        io.open(path, "w", encoding="utf-8", newline="").write(out); ok += 1

print(f"\nresult: {ok} applied, {fail} failed")
