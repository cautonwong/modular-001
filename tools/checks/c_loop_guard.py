"""Small C loop scanner shared by the driver and SoC wait-bound checkers.

The scanner is lexical: it finds `for`/`while` loops in comment-stripped source
and accepts them only when an explicit bound is visible, or when the loop
matches the narrow legal whitelist documented in
docs/guides/device-driver.md.
"""
from __future__ import annotations

import re
from dataclasses import dataclass

CONTROL_WORDS = {
    "if", "else", "for", "while", "switch", "case", "default", "do",
    "return", "sizeof", "typeof", "_Alignof", "static_assert",
}

_ATTRIBUTE = re.compile(
    r"__attribute__\s*\(\((?:[^()]|\([^()]*\))*\)\)")
FUNC_DEF = re.compile(
    r"(?m)^[ \t]*(?:[A-Za-z_][\w \t\r\n*]*?)\b([A-Za-z_]\w*)\s*\("
    r"[^;{}]*\)\s*\{")
LOOP_HEAD = re.compile(r"\b(for|while)\b\s*\(")
FAULT_NAME = re.compile(
    r"(?i)(default|exception|fault|assert|trap|halt|panic|error|reset)")
DATA_COPY_TOKENS = ("_sdata", "_sidata", "_edata", "_sbss", "_ebss")


@dataclass
class Loop:
    kind: str
    condition: str
    update: str
    body: str
    function: str
    line: int


def strip_comments(text: str) -> str:
    """Blank comments while keeping newlines so line numbers stay stable."""
    def blank(match: re.Match[str]) -> str:
        return "".join("\n" if ch == "\n" else " " for ch in match.group(0))

    text = re.sub(r"/\*.*?\*/", blank, text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", blank, text)


def _blank(match: re.Match[str]) -> str:
    return "".join("\n" if ch == "\n" else " " for ch in match.group(0))


def _strip_attributes(code: str) -> str:
    return _ATTRIBUTE.sub(_blank, code)


def _skip_quoted(text: str, index: int) -> int:
    quote = text[index]
    index += 1
    while index < len(text):
        if text[index] == "\\":
            index += 2
            continue
        if text[index] == quote:
            return index + 1
        index += 1
    return index


def _match_delim(text: str, open_index: int, opening: str,
                 closing: str) -> int:
    depth = 0
    index = open_index
    while index < len(text):
        ch = text[index]
        if ch in "\"'":
            index = _skip_quoted(text, index)
            continue
        if ch == opening:
            depth += 1
        elif ch == closing:
            depth -= 1
            if depth == 0:
                return index
        index += 1
    return len(text) - 1


def _function_spans(text: str) -> list[tuple[int, int, str]]:
    spans = []
    for match in FUNC_DEF.finditer(text):
        name = match.group(1)
        if name in CONTROL_WORDS:
            continue
        brace = text.find("{", match.end() - 1)
        if brace < 0:
            continue
        end = _match_delim(text, brace, "{", "}")
        spans.append((match.start(), end, name))
    return spans


def _enclosing_function(spans: list[tuple[int, int, str]],
                        offset: int) -> str:
    best = ""
    best_start = -1
    for start, end, name in spans:
        if start <= offset <= end and start > best_start:
            best = name
            best_start = start
    return best


def find_loops(text: str) -> list[Loop]:
    code = _strip_attributes(strip_comments(text))
    spans = _function_spans(code)
    loops: list[Loop] = []
    for match in LOOP_HEAD.finditer(code):
        kind = match.group(1)
        open_paren = match.end() - 1
        close_paren = _match_delim(code, open_paren, "(", ")")
        raw_header = code[open_paren + 1:close_paren].strip()
        position = close_paren + 1
        while position < len(code) and code[position].isspace():
            position += 1
        if position < len(code) and code[position] == "{":
            end = _match_delim(code, position, "{", "}")
            body = code[position + 1:end]
        else:
            end = code.find(";", position)
            if end < 0:
                end = len(code) - 1
            body = code[position:end + 1]
        condition = raw_header
        update = ""
        if kind == "for":
            parts = raw_header.split(";")
            if len(parts) >= 3:
                condition = parts[1].strip()
                update = ";".join(parts[2:]).strip()
            else:
                condition = raw_header
        loops.append(Loop(
            kind=kind,
            condition=condition,
            update=update,
            body=body,
            function=_enclosing_function(spans, match.start()),
            line=code.count("\n", 0, match.start()) + 1,
        ))
    return loops


def _compact(value: str) -> str:
    return re.sub(r"\s+", "", value)


def is_fault_halt(loop: Loop) -> bool:
    if _compact(loop.condition) not in ("", "1", "1u", "true"):
        return False
    compact_body = _compact(loop.body).strip("{};")
    if "wfi" in loop.body:
        return True
    if compact_body == "" and FAULT_NAME.search(loop.function):
        return True
    return False


def is_data_bss_copy(loop: Loop) -> bool:
    haystack = loop.condition + "\n" + loop.body
    if not any(token in haystack for token in DATA_COPY_TOKENS):
        return False
    return ("*dst" in haystack or "*src" in haystack
            or "dst++" in haystack or "src++" in haystack)


def is_length_decrement_copy(loop: Loop) -> bool:
    match = re.search(r"\b([A-Za-z_]\w*)\s*(?:>|!=)\s*0\w*", loop.condition)
    if match is None:
        return False
    name = match.group(1)
    return bool(re.search(rf"(?:\b{name}\s*(?:--|=\s*{name}\s*-)|"
                          rf"--\s*{name}\b)", loop.body))


def _while_counter_guard(loop: Loop) -> bool:
    body = loop.body
    condition = loop.condition
    if re.search(r"\b(?:if|while)\s*\([^)]*(?:\+\+|--)[^)]*"
                 r"[<>]=?\s*[A-Za-z0-9_]+[^)]*\)", body) and (
                     "return" in body or "break" in body):
        return True
    if re.search(r"\bif\s*\([^)]*[<>]=?\s*(?:[0-9]+[uUlL]*|[A-Z_][A-Z0-9_]*)"
                 r"[^)]*\)", body) and (
                     "++" in body or "--" in body) and (
                     "return" in body or "break" in body):
        return True
    for name in re.findall(r"\b([A-Za-z_]\w*)\s*(?:<|<=|>|>=|!=)", condition):
        if re.search(rf"(?:\b{name}\s*(?:\+\+|--|\+=|-=)|"
                     rf"(?:\+\+|--)\s*{name}\b)", body):
            return True
    return False


def loop_is_bounded(loop: Loop, *, allow_whitelists: bool = True) -> bool:
    if allow_whitelists and (is_fault_halt(loop) or is_data_bss_copy(loop)
                             or is_length_decrement_copy(loop)):
        return True
    compact_cond = _compact(loop.condition)
    if compact_cond in ("", "1", "1u", "true"):
        return _while_counter_guard(loop)
    if loop.kind == "for":
        return (bool(re.search(r"(?:<|<=|>|>=)", loop.condition))
                and bool(loop.update))
    return _while_counter_guard(loop)


def functions(text: str) -> list[tuple[str, str, int]]:
    """Return (name, body, line) for each function definition found."""
    code = _strip_attributes(strip_comments(text))
    result: list[tuple[str, str, int]] = []
    for match in FUNC_DEF.finditer(code):
        name = match.group(1)
        if name in CONTROL_WORDS:
            continue
        brace = code.find("{", match.end() - 1)
        if brace < 0:
            continue
        end = _match_delim(code, brace, "{", "}")
        result.append((name, code[brace + 1:end],
                       code.count("\n", 0, match.start()) + 1))
    return result
