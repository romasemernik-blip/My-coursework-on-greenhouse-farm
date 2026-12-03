#!/usr/bin/env python3
"""Проверяет публичные/закрытые объявления методов в заголовках проекта.
Конструкторы, деструкторы и операторы не включаются в лимит предметных методов.
Это лёгкая архитектурная проверка, а не полноценный C++ парсер.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
LIMIT = 35
violations = []
checked = 0

for header in (ROOT / "Class").rglob("*.h"):
    source = header.read_text(encoding="utf-8", errors="replace")
    for match in re.finditer(r"\bclass\s+(\w+)[^{;]*\{", source):
        class_name = match.group(1)
        pos = match.end()
        depth = 1
        while pos < len(source) and depth:
            if source[pos] == "{":
                depth += 1
            elif source[pos] == "}":
                depth -= 1
            pos += 1
        body = source[match.end():pos - 1]
        count = 0
        for line in body.splitlines():
            item = line.strip()
            if not item or item.startswith(("//", "/*", "*", "#")):
                continue
            if "(" not in item or ")" not in item or ";" not in item:
                continue
            if re.search(rf"\b~?{re.escape(class_name)}\s*\(", item):
                continue
            if re.search(r"\boperator\s*[^ (]+", item):
                continue
            count += 1
        checked += 1
        if count > LIMIT:
            violations.append((str(header.relative_to(ROOT)), class_name, count))

print(f"Проверено классов: {checked}")
if violations:
    for path, name, count in violations:
        print(f"ПРЕВЫШЕН ЛИМИТ: {path}: {name} — {count} методов")
    raise SystemExit(1)
print(f"OK: ни один класс не превышает {LIMIT} методов.")
