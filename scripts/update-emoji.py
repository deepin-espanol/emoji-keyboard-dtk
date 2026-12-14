#!/usr/bin/env python3
"""Regenerate assets/data/emoji.json and the emoji image themes.

Downloads (sparse, shallow) the pinned upstream sources into a cache
directory and rebuilds:

  assets/data/emoji.json        from iamcal/emoji-data
  assets/emoji/<theme>/*.svg    one file per emoji.json imagePath

Every image is stored under the exact name used by emoji.json, so the app
never has to guess between "2764", "2764-FE0F" or "emoji_u2764".

Usage: scripts/update-emoji.py [--cache DIR] [--offline]
"""
import argparse
import json
import re
import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets'

# name: (repository, ref, sparse paths)
SOURCES = {
    'emoji-data': ('https://github.com/iamcal/emoji-data',
                   'e77759c296ed37beb0dbd63908b43d8619509c6d',  # Unicode 17.0
                   ['/emoji_pretty.json']),
    'blobmoji': ('https://github.com/C1710/blobmoji',
                 '7dd14d2b0141693485fd26bc35817bd290352a79',  # Emoji 15.0 (archivado)
                 ['/svg/', '/third_party/region-flags/svg/']),
    'emojitwo': ('https://github.com/EmojiTwo/emojitwo',
                 '311eff547b3ff4a61fdbae897dd09d41416048fc',
                 ['/svg/']),
    'noto-emoji': ('https://github.com/googlefonts/noto-emoji',
                   'v2026-09-24-unicode18_0',
                   ['/2D/svg/', '/third_party/region-flags/waved-svg/']),
    'openmoji': ('https://github.com/hfg-gmuend/openmoji',
                 '17.0.0',
                 ['/color/svg/']),
    'twemoji': ('https://github.com/jdecked/twemoji',
                'v17.0.3',
                ['/assets/svg/']),
}

# Blobmoji names its files after the CLDR name ("artist dark skin tone.svg"):
# they are resolved with the Unicode emoji-test.txt tables.
EMOJI_TEST = {
    '15.0': 'https://www.unicode.org/Public/emoji/15.0/emoji-test.txt',
    '17.0': 'https://www.unicode.org/Public/17.0.0/emoji/emoji-test.txt',
}

# theme: (main svg dir, flags dir named by region code or None, files named by CLDR name)
THEMES = {
    'blobmoji': ('svg', 'third_party/region-flags/svg', True),
    'emojitwo': ('svg', None, False),
    'noto-emoji': ('2D/svg', 'third_party/region-flags/waved-svg', False),
    'openmoji': ('color/svg', None, False),
    'twemoji': ('assets/svg', None, False),
}

CATEGORIES = [
    {'name': 'Recent', 'categories': [], 'icon': 'recent.svg'},
    {'name': 'People', 'categories': ['Smileys & Emotion', 'People & Body'], 'icon': 'people.svg'},
    {'name': 'Nature', 'categories': ['Animals & Nature'], 'icon': 'nature.svg'},
    {'name': 'Food', 'categories': ['Food & Drink'], 'icon': 'foods.svg'},
    {'name': 'Travel', 'categories': ['Travel & Places'], 'icon': 'travel.svg'},
    {'name': 'Activities', 'categories': ['Activities'], 'icon': 'activity.svg'},
    {'name': 'Objects', 'categories': ['Objects'], 'icon': 'objects.svg'},
    {'name': 'Symbols', 'categories': ['Symbols'], 'icon': 'symbols.svg'},
    {'name': 'Flags', 'categories': ['Flags'], 'icon': 'flags.svg'},
]
SKIN_TONES = ['1F3FB', '1F3FC', '1F3FD', '1F3FE', '1F3FF']


def run(*args, cwd=None):
    subprocess.run(args, cwd=cwd, check=True)


def fetch(cache: Path, name: str):
    url, ref, paths = SOURCES[name]
    dest = cache / name
    stamp = dest / '.fetched-ref'
    wanted = ' '.join([ref, *paths])
    if stamp.exists() and stamp.read_text().strip() == wanted:
        return dest
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True)
    print(f'Descargando {name} ({ref})…', flush=True)
    run('git', 'init', '-q', cwd=dest)
    run('git', 'remote', 'add', 'origin', url, cwd=dest)
    run('git', 'sparse-checkout', 'set', '--no-cone', *paths, cwd=dest)
    run('git', 'fetch', '-q', '--depth', '1', '--filter=blob:none', 'origin', ref, cwd=dest)
    run('git', 'checkout', '-q', 'FETCH_HEAD', cwd=dest)
    stamp.write_text(wanted + '\n')
    return dest


def fetch_emoji_test(cache: Path, offline: bool):
    tables = []
    for version, url in EMOJI_TEST.items():
        dest = cache / 'unicode' / f'emoji-test-{version}.txt'
        if not dest.exists() and not offline:
            print(f'Descargando emoji-test.txt {version}…', flush=True)
            dest.parent.mkdir(parents=True, exist_ok=True)
            with urllib.request.urlopen(url) as r:
                dest.write_bytes(r.read())
        tables.append(dest)
    return tables


# Same normalisation as blobmoji's convert_filenames.py
_DELIM = re.compile(r'[-_. ]')
_REMOVE = re.compile(r"""[,*\\/:'"()]""")
_TEST_LINE = re.compile(r'^([0-9A-Fa-f ]+?)\s*;\s*[a-z-]+\s*#\s*\S+\s+E\d+\.\d+\s+(.+)$')


def normalize_name(name):
    return ' '.join(_REMOVE.sub('', part) for part in _DELIM.split(name)).lower()


def load_names(tables):
    names = {}
    for table in tables:
        for line in table.read_text(encoding='utf-8').splitlines():
            m = _TEST_LINE.match(line.strip())
            if m:
                cps = [int(c, 16) for c in m.group(1).split()]
                names[normalize_name(m.group(2))] = key_of(cps)
    return names


def key_of(codepoints):
    """Codepoints without FE0F: the canonical lookup key."""
    return tuple(c for c in codepoints if c != 0xFE0F)


def parse_hex(stem):
    stem = stem.lower()
    if stem.startswith('emoji_u'):
        stem = stem[len('emoji_u'):]
    parts = re.split(r'[-_]', stem)
    try:
        return [int(p, 16) for p in parts if p]
    except ValueError:
        return None


def region_to_codepoints(code):
    """'US' -> regional indicators, 'GB-ENG' -> tag sequence."""
    code = code.upper()
    if re.fullmatch(r'[A-Z]{2}', code):
        return [0x1F1E6 + ord(c) - ord('A') for c in code]
    m = re.fullmatch(r'([A-Z]{2})-([A-Z0-9]{1,3})', code)
    if m:
        tag = (m.group(1) + m.group(2)).lower()
        return [0x1F3F4] + [0xE0000 + ord(c) for c in tag] + [0xE007F]
    return None


def index_theme(src: Path, svg_dir, flags_dir, names=None):
    index = {}
    for f in sorted((src / svg_dir).glob('*.svg')):
        if names is not None and not f.stem.lower().startswith('emoji_u'):
            key = names.get(normalize_name(f.stem))
            if key:
                index.setdefault(key, f)
            continue
        cps = parse_hex(f.stem)
        if cps:
            index.setdefault(key_of(cps), f)
    if flags_dir:
        for f in sorted((src / flags_dir).glob('*.svg')):
            cps = region_to_codepoints(f.stem) or parse_hex(f.stem)
            if cps:
                index.setdefault(key_of(cps), f)
    return index


def unified_to_points(unified):
    return [int(c, 16) for c in unified.split('-')]


def emoticon_owners(raw):
    """One emoji per emoticon: several share e.g. "<3" as their `text`.

    Preference: `text` and `texts` agree, then listed in `texts`, then `text`.
    Only emoticons that appear as some `text` are kept (as the original app).
    """
    owners = {}
    for emoticon in {e['text'] for e in raw if e.get('text')}:
        tiers = (
            lambda e: e.get('text') == emoticon and emoticon in (e.get('texts') or []),
            lambda e: emoticon in (e.get('texts') or []),
            lambda e: e.get('text') == emoticon,
        )
        for match in tiers:
            found = [e for e in raw if match(e)]
            if found:
                owners[found[0]['unified']] = emoticon
                break
    return owners


def build_data(raw):
    by_category = {}
    raw = sorted((e for e in raw if not e.get('obsoleted_by')),
                 key=lambda e: e.get('sort_order', 0))
    owners = emoticon_owners(raw)
    for item in raw:
        points = unified_to_points(item['unified'])
        image = item['unified'] + '.svg'
        emoji = {
            'name': item['name'],
            'codePoints': points,
            'imagePath': image,
            'char': ''.join(chr(c) for c in points),
            'shortText': owners.get(item['unified'], ''),
            'shortName': ':{}:'.format(item['short_name']),
            'skinTones': {},
        }
        variations = item.get('skin_variations') or {}
        for tone in SKIN_TONES:
            var = variations.get(tone)
            if var:
                emoji['skinTones'][tone] = {
                    'codePoints': unified_to_points(var['unified']),
                    'imagePath': var['unified'] + '.svg',
                }
            else:
                emoji['skinTones'][tone] = {'codePoints': points, 'imagePath': image}
        emoji['skinTones']['null'] = {'codePoints': points, 'imagePath': image}
        by_category.setdefault(item['category'], []).append(emoji)

    result = {}
    for cat in CATEGORIES:
        result[cat['name']] = [e for sub in cat['categories'] for e in by_category.get(sub, [])]
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--cache', type=Path, default=ROOT / 'build-emoji-sources',
                    help='directorio para las fuentes descargadas')
    ap.add_argument('--offline', action='store_true', help='no descargar, usar la caché')
    args = ap.parse_args()
    cache = args.cache.resolve()

    src = {}
    for name in SOURCES:
        src[name] = cache / name if args.offline else fetch(cache, name)

    names = load_names(fetch_emoji_test(cache, args.offline))
    raw = json.loads((src['emoji-data'] / 'emoji_pretty.json').read_text(encoding='utf-8'))
    data = build_data(raw)

    images = {}  # imagePath -> codepoints
    for emojis in data.values():
        for e in emojis:
            for tone in e['skinTones'].values():
                images[tone['imagePath']] = tone['codePoints']

    (ASSETS / 'data').mkdir(parents=True, exist_ok=True)
    (ASSETS / 'data' / 'emoji.json').write_text(json.dumps(data, ensure_ascii=True), encoding='utf-8')
    (ASSETS / 'data' / 'categories.json').write_text(json.dumps(CATEGORIES), encoding='utf-8')
    count = sum(len(v) for v in data.values())
    print(f'emoji.json: {count} emoji, {len(images)} imágenes distintas')

    for theme, (svg_dir, flags_dir, by_name) in THEMES.items():
        index = index_theme(src[theme], svg_dir, flags_dir, names if by_name else None)
        out = ASSETS / 'emoji' / theme
        if out.exists():
            shutil.rmtree(out)
        out.mkdir(parents=True)
        found = 0
        for image, points in sorted(images.items()):
            f = index.get(key_of(points))
            if f:
                shutil.copyfile(f, out / image)
                found += 1
        print(f'{theme:11s} {found:5d}/{len(images)} imágenes')


if __name__ == '__main__':
    sys.exit(main())
