#!/usr/bin/env python3
# JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17
"""Generate the Java dictionary from the authoritative C wire dictionary."""
import argparse
from pathlib import Path
import re

android = Path(__file__).resolve().parents[1]
header = android.parents[1] / "libraries/common/jac-client-keywords.h"
target = android / "app/src/main/java/org/jac/console/protocol/Keywords.java"
text = header.read_text(encoding="utf-8")
entries = re.findall(r'^#define JAC_CODE_([A-Z_]+)\s+"([A-Z]{2})"\s*$', text, re.M)
listing = text.split("#define JAC_KEYWORD_LIST(X)", 1)[1].split("#if", 1)[0]
names = re.findall(r'\bX\(([A-Z_]+)\)', listing)
table = dict(entries)
codes = list(table.values())
if (not entries or len(entries) != len(table) or len(names) != len(table)
        or set(names) != set(table) or len(codes) != len(set(codes))
        or set(codes) & {"AN", "AY", "BZ", "MO"}):
    raise SystemExit("Invalid or inconsistent JAC keyword dictionary")
out = """/* JAC - JSON Automation Console | Paul Duke | MIT
 * Generated from libraries/common/jac-client-keywords.h; DO NOT EDIT.
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.protocol;

import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Map;

final class Keywords {
    static final Map<String, String> ENCODE;
    static final Map<String, String> DECODE;
    static {
        Map<String, String> encode = new LinkedHashMap<>();
"""
out += "".join(f'        encode.put("{name}", "{table[name]}");\n' for name in names)
out += """        Map<String, String> decode = new LinkedHashMap<>();
        encode.forEach((word, code) -> decode.put(code, word));
        ENCODE = Collections.unmodifiableMap(encode);
        DECODE = Collections.unmodifiableMap(decode);
    }
    private Keywords() {}
}
"""
parser = argparse.ArgumentParser()
parser.add_argument("--check", action="store_true")
args = parser.parse_args()
if args.check:
    if not target.exists() or target.read_text(encoding="utf-8") != out:
        raise SystemExit("Generated dictionary is stale; run tools/generate-keywords.py")
else:
    target.write_text(out, encoding="utf-8")
print(f"JAC dictionary: {len(names)} unique permanent codes")
