"""Read the enums, tables and values out of the C++ of the game's engine."""

import re
from pathlib import Path

RESOURCE = re.compile(r"dRes_INDEX_(\w+?)_(BM[DE]|BDL|BCK)_(\w+)_e\s*=\s*(0x\w+)")
TABLE = re.compile(
    r"^[ \t]*(?:static|const|constexpr|extern|char|u8|s8|u16|s16|u32|int|daNpc\w*|dItem\w*)\b[\w \t*:&]*?"
    r"\b(\w+)[ \t]*(?:\[[^\]\n]*\][ \t]*)*=(?!=)\s*",
    re.M,
)
TOKEN = re.compile(r'"(?:[^"\\]|\\.)*"|\{|\}|,|[^,{}"]+')
INTEGER = re.compile(r"^-?(?:0[xX][0-9a-fA-F]+|\d+)[uUlL]*$")
CAST = re.compile(r"^\(\s*(?:const\s+)?(?:unsigned\s+)?\w+\s*\**\s*\)\s*(?=[\w(\"-])")

OBJECT_NAME = re.compile(r'OBJNAME\("([^"]+)",\s*fpcNm_(\w+)_e,\s*(-?\w+)\)')
PROFILE = re.compile(r"g_profile_(\w+)\s*=\s*\{(.*?)\};", re.S)


def strip_comments(text):
    pattern = r'"(?:[^"\\\n]|\\.)*"|//[^\n]*|/\*.*?\*/'
    return re.sub(pattern, lambda m: m[0] if m[0][0] == '"' else " ", text, flags=re.S)


def strip_debug(text):
    out, stack = [], []
    for line in text.split("\n"):
        word = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if not word:
            if all(stack):
                out.append(line)
        elif word[1] == "endif":
            if stack:
                stack.pop()
        elif word[1] in ("else", "elif"):
            if stack:
                stack[-1] = not stack[-1]
        else:
            stack.append(not compiled_out(word[1], word[2].strip()))
    return "\n".join(out)


def compiled_out(word, test):
    if word == "ifdef":
        return test == "DEBUG"
    return word == "if" and (test in ("DEBUG", "0") or "Shield" in test or "SHIELD" in test)


def match_bracket(text, start):
    pairs = {"(": ")", "{": "}", "[": "]"}
    depth, quoted = 0, False
    for at in range(start, len(text)):
        char = text[at]
        if char == '"' and text[at - 1] != "\\":
            quoted = not quoted
        elif not quoted and char in pairs:
            depth += 1
        elif not quoted and char in pairs.values():
            depth -= 1
            if depth == 0:
                return at
    return len(text)


def split_args(text):
    out, last, at = [], 0, 0
    while at < len(text):
        if text[at] in "([{":
            at = match_bracket(text, at)
        elif text[at] == '"':
            at = text.index('"', at + 1)
        elif text[at] == ",":
            out.append(text[last:at].strip())
            last = at + 1
        at += 1
    out.append(text[last:].strip())
    return out


def parse_table(text):
    stack = [[]]
    for token in TOKEN.findall(text):
        if token == "{":
            stack.append([])
        elif token == "}":
            done = stack.pop()
            stack[-1].append(done)
        elif token != "," and token.strip():
            stack[-1].append(token.strip())
    return stack[0][0] if stack[0] else []


def read_enums(text):
    out = {}
    for body in re.findall(r"\benum\b[^{;]*\{(.*?)\}", text, re.S):
        value = 0
        for entry in body.split(","):
            name, _, given = (part.strip() for part in entry.partition("="))
            if not re.fullmatch(r"\w+", name):
                continue
            if given:
                value = int(given.rstrip("uU"), 0) if INTEGER.match(given) else out.get(given)
            if value is None:
                break
            out[name] = str(value)
            value += 1
    return out


def read_tables(text):
    out = {}
    for name, value in re.findall(r"^\s*#define\s+(\w+)\s+(\S.*?)\s*$", text, re.M):
        out[name] = value
    for match in TABLE.finditer(text):
        start = match.end()
        if text[start : start + 1] == "{":
            out[match[1]] = parse_table(text[start : match_bracket(text, start) + 1])
        else:
            out[match[1]] = text[start : text.find(";", start)].strip()
    return out


def source_paths(engine):
    named, listed = {}, {}
    for path in sorted((engine / "src/d").rglob("*.cpp")):
        text = path.read_text(errors="replace")
        for name, body in PROFILE.findall(text):
            named.setdefault(name.lower(), path)
            process = re.search(r"fpcNm_(\w+)_e", body)
            if process:
                listed.setdefault(process[1].lower(), path)
    return {**listed, **named}


def actor_names(engine):
    text = strip_comments((engine / "src/d/d_stage.cpp").read_text(errors="replace"))
    names = {}
    for name, process, _ in OBJECT_NAME.findall(text):
        names.setdefault(name, process)
    return names


class Resources:
    def __init__(self, folder, files):
        self.files = {}
        self.names = {}
        self.index = {}
        for path in sorted(folder.glob("*.h")):
            text = path.read_text(errors="replace")
            self.names[path.stem.lower()] = path.stem
            entries = self.files.setdefault(path.stem, {})
            for arc, kind, name, value in RESOURCE.findall(text):
                file = f"{name.lower()}.{kind.lower()}"
                entries[int(value, 16)] = files.get(f"{path.stem}/{file}", file)
                self.index[f"dRes_INDEX_{arc}_{kind}_{name}_e"] = value

    def file(self, archive, entry):
        archive = self.names.get(archive.lower(), archive)
        entries = self.files.get(archive, {})
        if isinstance(entry, int):
            return archive, entries.get(entry)
        return archive, entry.lower() if entry.lower() in entries.values() else None


class Source:
    def __init__(self, path, include, resources):
        self.path = path
        self.resources = resources
        self.text = self.load(path)
        headers = re.findall(r'#include "(d/actor/[\w/.]+)"', self.text)
        shared = [include / name for name in headers if (include / name).exists()]
        header = "\n".join(self.load(name) for name in shared if self.owns(name))
        self.names = dict(resources.index)
        for text in (header, self.text):
            self.names.update(read_enums(text))
            self.names.update(read_tables(text))
        self.header = header

    def load(self, path):
        text = strip_debug(strip_comments(path.read_text(errors="replace")))
        for name in re.findall(r'#include "([\w/.]+\.inc)"', text):
            extra = path.parent / Path(name).name
            if extra.exists():
                text += strip_debug(strip_comments(extra.read_text(errors="replace")))
        return text

    def owns(self, header):
        mine = self.path.stem.lower().replace("_", "")
        return header.stem.lower().replace("_", "") == mine

    def files(self, archives, entries):
        found = [
            self.resources.file(archive, entry)
            for archive in self.values(archives)
            for entry in self.values(entries)
            if isinstance(archive, str) and archive
        ]
        return unique(file for file in found if file[1])

    def bodies(self, name):
        out = []
        for text in (self.text, self.header):
            for match in re.finditer(r"\b" + name + r"\s*\([^;{}()]*\)\s*(?:const\s*)?\{", text):
                start = match.end() - 1
                out.append(text[start : match_bracket(text, start) + 1])
        return out

    def values(self, text, depth=0):
        text = text.strip()
        while (match := CAST.match(text)) or text.startswith("static_cast<"):
            text = text[match.end() :] if match else text[text.index(">") + 1 :]
        if text.startswith("(") and match_bracket(text, 0) == len(text) - 1:
            return self.values(text[1:-1], depth)
        if text.startswith('"'):
            return [text.strip('"')]
        if INTEGER.match(text):
            return [int(text.rstrip("uUlL"), 0)]
        if depth > 6:
            return []
        choice = re.match(r"[^?\"]*\?([^:]*):(.*)$", text, re.S)
        if choice:
            return self.values(choice[1], depth + 1) + self.values(choice[2], depth + 1)
        return self.named(text, depth)

    def named(self, text, depth):
        path = re.match(r"^(?:[\w.]+->|this->|\w+::|\w+\.)*(\w+)\s*(.*)$", text, re.S)
        if not path:
            return []
        name, rest = path[1], path[2].strip()
        if rest.startswith("("):
            found = [re.findall(r"\breturn\s+([^;]+);", body) for body in self.bodies(name)]
            return self.all_values(flatten(found), depth)
        if name in self.names:
            return self.pick(self.names[name], rest, depth)
        sets = re.findall(r"\b" + name + r"(?:\s*\[[^\]]*\])*\s*=(?!=)\s*([^;]+);", self.text)
        return self.all_values(sets, depth)

    def all_values(self, texts, depth):
        out = []
        for text in texts:
            out += [value for value in self.values(text, depth + 1) if value not in out]
        return out

    def pick(self, table, rest, depth):
        found = [table]
        while rest.startswith("["):
            end = match_bracket(rest, 0)
            at = self.values(rest[1:end], depth + 1)
            rest = rest[end + 1 :].strip()
            rows = [row for row in found if isinstance(row, list)]
            if len(at) == 1 and isinstance(at[0], int):
                found = [row[at[0]] for row in rows if 0 <= at[0] < len(row)]
            else:
                found = [item for row in rows for item in row]
        return self.all_values(flatten(found), depth)


def flatten(items):
    out = []
    for item in items:
        out += flatten(item) if isinstance(item, list) else [item]
    return out


def unique(items):
    return list(dict.fromkeys(items))
