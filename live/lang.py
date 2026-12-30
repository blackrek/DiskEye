"""Builds lang.inc from the files of the lang folder: python lang.py

Every file is one language. en.txt is the pattern: it has all the keys, and what another
file does not have is shown in English. A mistake in a file stops the build.
"""
import re
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
folder = here.parent / 'lang'
LINE = re.compile(r'([a-z][a-z0-9_]*) = (.*)')
CODE = re.compile(r'[a-z]{2,3}(-[A-Za-z0-9]{2,8})*')
SLOT = re.compile(r'\{[a-z]+\}')


def read(path, faults):
    """The texts of one file by their keys."""
    texts = {}
    try:
        lines = path.read_text(encoding='utf-8-sig').splitlines()
    except UnicodeDecodeError:
        faults.append(f'{path.name}: not UTF-8')
        return texts
    for at, line in enumerate(lines, 1):
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        found = LINE.fullmatch(line)
        if not found or not found[2].strip():
            faults.append(f'{path.name}:{at}: expected "key = text": {line}')
        elif found[1] in texts:
            faults.append(f'{path.name}:{at}: the key {found[1]} is here twice')
        else:
            texts[found[1]] = found[2].strip()
    return texts


def check(name, texts, pattern, faults):
    for key, text in texts.items():
        if key not in pattern:
            faults.append(f'{name}: unknown key {key}')
        elif sorted(SLOT.findall(text)) != sorted(SLOT.findall(pattern[key])):
            slots = ' '.join(SLOT.findall(pattern[key])) or 'no names in braces'
            faults.append(f'{name}: {key} must have {slots}: {text}')
        elif re.search(r'\\(?!n)', text) or re.search(r'[\0-\x1f]', text):
            faults.append(f'{name}: {key}: only \\n may follow a backslash: {text}')
    if 'language' not in texts:
        faults.append(f'{name}: no name of the language')
    if 'number' in texts and not re.fullmatch(r'1\D?234\D5', texts['number']):
        faults.append(f'{name}: number is 1234.5 written your way, not {texts["number"]}')
    for key in ('units', 'units_1024'):
        if key in texts and len(texts[key].split()) != 6:
            faults.append(f'{name}: {key} must have six units')


def quoted(text):
    return '"' + text.replace('"', '\\"') + '\\0"'


def main():
    faults = []
    pattern = read(folder / 'en.txt', faults)
    languages = {'en': pattern}
    for path in sorted(folder.glob('*.txt')):
        if not CODE.fullmatch(path.stem):
            faults.append(f'{path.name}: the name of a file is the code of a language, such as de.txt or pt-BR.txt')
        elif path.stem != 'en':
            languages[path.stem] = read(path, faults)
    for code, texts in languages.items():
        check(code + '.txt', texts, pattern, faults)
        absent = [key for key in pattern if key not in texts]
        if absent:
            print(f'{code}.txt: {len(absent)} of {len(pattern)} texts are still in English: {", ".join(absent)}')
    if faults:
        sys.exit('\n'.join(faults))
    out = ['// Built by lang.py from the files of the lang folder.',
           f'constexpr int textCount={len(pattern)};',
           'struct Texts{const char ' + ','.join('*' + key for key in pattern) + ';};',
           'constexpr const char* textNames=' + '\n'.join(quoted(key) for key in pattern) + ';',
           'struct BuiltIn{const char* code;const char* text;};',
           'constexpr BuiltIn builtIn[]={']
    for code, texts in languages.items():
        out.append('{"' + code + '",' + '\n'.join(quoted(texts.get(key, '')) for key in pattern) + '},')
    out.append('};\n')
    target, text = here / 'lang.inc', '\n'.join(out)
    if not target.exists() or target.read_text(encoding='utf-8') != text:
        target.write_text(text, encoding='utf-8', newline='\n')
    print('languages: ' + ', '.join(languages))


main()
