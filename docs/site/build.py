#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Make the website in build/site: the home page (home.html), the guides (docs/*.md), the examples, and the API from the comments in
sdk/include/synkit (collected by Doxygen, which must be installed). Fails when a link leads nowhere.

  python3 docs/site/build.py
"""
import html, json, re, shutil, subprocess, sys
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / 'build/site'
XML = ROOT / 'build/doxygen/xml'
GITHUB = 'https://github.com/carp3/synkit3'
VERSION = re.search(r"VERSION = '([\d.]+)'", (ROOT / 'tools/toolchain.py').read_text())[1]

START = [('start', 'Get started'), ('runtime', 'What works on the unit'), ('commands', 'Commands and project files'), ('install', 'Installing on a unit')]
GUIDES = [('car-data', 'Car data'), ('signals', 'Car signals by name'), ('signal-names', 'List of all signals'), ('can', 'CAN messages'), ('usb', 'USB devices'), ('audio', 'Sound'), ('qml', 'QML reference')]
EXAMPLES = {
    'hello': ('hello', 'The smallest app with a QML screen and a C++ class behind it.', 'hello.png'),
    'dashboard': ('dashboard', 'Speed, compass, position, buttons, temperature and parking sensors, in QML only.', 'dashboard.png'),
    'camera': ('camera', "The rear view camera's picture inside an app, flipping in 3D. C and OpenGL ES 2.", 'camera.jpg'),
    'signals': ('signals', 'Everything the car sends, live. It also leads through a test in the car and records what changes.', 'signals.png'),
    'canwatch': ('canwatch', 'Prints CAN messages when they change and marks the new bytes. C, without a window.', None),
}
API = ['car', 'buttons', 'signals', 'can', 'items', 'usb', 'gfx', 'camera', 'audio', 'speakers', 'qml', 'app']

TITLES = {f'{k}.md': t for k, t in START + GUIDES} | {f'examples/{k}': f'the example {k}' for k in EXAMPLES}      # links that only say a file's name

esc = html.escape
links = {}          # Doxygen's id -> address
names = {}          # name in the API -> address
search = []         # [title, address, where it is, words]


# ---- colours in code ------------------------------------------------------------------------------------------------------------
WORDS = {
    'c': 'auto bool break case char class const constexpr continue default delete do double else enum explicit extern false float for if inline int long '
         'namespace new noexcept nullptr operator private protected public return short signed signals sizeof slots static struct switch template this true '
         'typedef typename union unsigned using virtual void volatile while size_t Q_OBJECT Q_INVOKABLE Q_PROPERTY',
    'qml': 'import property function var let const return if else for while true false undefined null new readonly signal alias int real bool string color list',
    'json': 'true false null', 'bash': ''}
WORDS['cpp'] = WORDS['c']


def code(text, lang):
    lang = lang or 'text'
    comment = r'#[^\n]*' if lang == 'bash' else r'//[^\n]*|/\*.*?\*/'
    token = re.compile(rf'(?P<pre>^[ \t]*#[ \t]*\w+[^\n]*)|(?P<com>(?<!:){comment})|(?P<str>"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')'
                       r'|(?P<num>\b(?:0x[\da-fA-F]+|\d+(?:\.\d+)?f?)\b)|(?P<word>[A-Za-z_]\w*)', re.S | re.M)
    words = set(WORDS.get(lang, '').split())

    def paint(m):
        kind, t = m.lastgroup, m[0]
        if kind == 'pre' and lang not in ('c', 'cpp'):
            return f'<i class="com">{esc(t)}</i>' if lang == 'bash' else esc(t)
        if kind == 'word':
            if t in words and not (lang == 'qml' and text[m.end():m.end() + 1] == ':'):        # `color: ...` is a name there
                return f'<b>{t}</b>'
            if t in names and lang in ('c', 'cpp'):
                return f'<a href="{names[t]}">{t}</a>'
            return f'<i class="typ">{t}</i>' if lang == 'qml' and re.match(r'[A-Z]', t) else t
        return f'<i class="{kind}">{esc(t)}</i>'

    out, at = [], 0
    for m in token.finditer(text):
        if lang in ('text', 'bash') and m.lastgroup in ('num', 'word'):
            continue
        out += [esc(text[at:m.start()]), paint(m)] if m.start() >= at else []
        at = max(at, m.end())
    return ''.join(out) + esc(text[at:])


def block(text, lang=''):
    return f'<div class="code"><pre><code>{code(text.strip(chr(10)), lang)}</code></pre></div>'


# ---- Markdown, as much of it as the guides use ----------------------------------------------------------------------------------
def slug(text):
    return re.sub(r'[^\w\- ]', '', re.sub(r'<[^>]+>', '', html.unescape(text)).lower()).strip().replace(' ', '-')


def target(url, base):
    """where a link in a file of the repository leads on the website; `base` is the file's folder"""
    if re.match(r'\w+:|#', url):
        return url
    path, _, anchor = url.partition('#')
    f = (base / path).resolve()
    rel = f.relative_to(ROOT).as_posix()
    if not f.exists():
        sys.exit(f'{base}: no such file: {url}')
    if m := re.fullmatch(r'docs/([\w-]+)\.md', rel):
        return m[1] + '.html' + ('#' + anchor if anchor else '')
    if rel == 'docs/signal-names.txt':
        return 'signal-names.html'
    if m := re.fullmatch(r'examples/(\w+)', rel):
        return f'example-{m[1]}.html'
    return f'{GITHUB}/{"tree" if f.is_dir() else "blob"}/main/{rel}'


def inline(text, base):
    kept = []

    def keep(s):
        kept.append(s)
        return f'\0{len(kept) - 1}\0'

    def ticks(m):
        t = m[1]
        name = re.match(r'(\w+)(\(\))?$', t)
        s = f'<code>{esc(t)}</code>'
        if name and name[1] in names:
            s = f'<a href="{names[name[1]]}">{s}</a>'
        elif re.fullmatch(r'synkit/\w+\.h', t):
            s = f'<a href="{GITHUB}/blob/main/sdk/include/{t}">{s}</a>'
        return keep(s)
    text = re.sub(r'`([^`]+)`', ticks, text)
    text = esc(text, quote=False)
    text = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', lambda m: f'<a href="{esc(target(m[2], base))}">{TITLES.get(m[1], m[1])}</a>', text)
    text = re.sub(r'\*\*(.+?)\*\*', r'<strong>\1</strong>', text)
    text = re.sub(r'(?<![\w*])\*([^*\s][^*]*)\*(?![\w*])', r'<em>\1</em>', text)
    while '\0' in text:
        text = re.sub('\0(\\d+)\0', lambda m: kept[int(m[1])], text)
    return re.sub(r'<a [^>]*>(<a [^>]*>.*?</a>)</a>', r'\1', text)


def row_id(cells, heads):
    """a row of the QML reference can be linked to and found: "speed", "buttonPressed" ..."""
    if not heads or heads[0][1] != 'QML reference':
        return ''
    found = re.findall(r'`(?:bool )?(\w+)[`(]', cells[0])
    for name in found:
        search.append([('car.' if heads[-1][1] != 'Signals' else '') + name, f'qml.html#{found[0]}', 'QML', re.sub(r'[`*]|\[|\]\([^)]*\)|,? [Ss]ee \[.*', '', cells[2] if len(cells) > 2 else cells[1])])
    return f' id="{found[0]}"' if found else ''


def markdown(text, base):
    """-> html, [(level, title, id)]"""
    lines, out, heads, i = text.split('\n'), [], [], 0
    inl = lambda t: inline(t, base)
    special = re.compile(r'#{1,4} |```|\||\* |\d+\. ')
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
        elif line.startswith('```'):
            j = lines.index('```', i + 1)
            out.append(block('\n'.join(lines[i + 1:j]), line[3:].strip()))
            i = j + 1
        elif m := re.match(r'(#{1,4}) (.*)', line):
            t = inl(m[2])
            same = sum(slug(h[1]) == slug(t) for h in heads)
            ident = slug(t) + (f'-{same}' if same else '')              # as on GitHub
            heads.append((len(m[1]), re.sub(r'<[^>]+>', '', t), ident))
            out.append(f'<h{len(m[1])} id="{ident}">{t}</h{len(m[1])}>')
            i += 1
        elif line.startswith('|'):
            rows = []
            while i < len(lines) and lines[i].startswith('|'):
                rows.append([c.strip() for c in lines[i].strip().strip('|').split('|')])
                i += 1
            head = ''.join(f'<th>{inl(c)}</th>' for c in rows[0])
            out.append('<div class="wide"><table>' + (f'<thead><tr>{head}</tr></thead>' if any(rows[0]) else '') + '<tbody>'
                       + ''.join(f'<tr{row_id(r, heads)}>' + ''.join(f'<td>{inl(c)}</td>' for c in r) + '</tr>' for r in rows[2:]) + '</tbody></table></div>')
        elif m := re.match(r'(\* |\d+\. )', line):
            tag, items = 'ul' if line[0] == '*' else 'ol', []
            while i < len(lines) and (n := re.match(r'\* ' if tag == 'ul' else r'\d+\. ', lines[i])):
                item = [lines[i][n.end():]]
                i += 1
                while i < len(lines) and lines[i].startswith('  '):
                    item.append(lines[i].strip())
                    i += 1
                items.append(f'<li>{inl(" ".join(item))}</li>')
            out.append(f'<{tag}>{"".join(items)}</{tag}>')
        else:
            para = []
            while i < len(lines) and lines[i].strip() and not (para and special.match(lines[i])):
                para.append(lines[i])
                i += 1
            out.append(f'<p>{inl(" ".join(para))}</p>')
    return '\n'.join(out), heads


# ---- the API, from Doxygen's XML ------------------------------------------------------------------------------------------------
def words(e):
    """an element of a comment -> html, without the parts shown elsewhere (parameters, return value)"""
    if e is None:
        return ''
    out = esc(e.text or '', quote=False)
    for c in e:
        inner = '' if c.tag in ('programlisting', 'parameterlist') else words(c)
        if c.tag == 'ref':
            if c.get('refid') != 'namespacesynkit':              # the word "synkit" is no link
                inner = f'<a href="{links[c.get("refid")]}">{inner}</a>'
        elif c.tag == 'computeroutput':
            inner = f'<code>{inner}</code>'
        elif c.tag == 'bold':
            inner = f'<strong>{inner}</strong>'
        elif c.tag == 'programlisting':
            for sp in c.iter('sp'):
                sp.text = ' '
            inner = '</p>' + block('\n'.join(''.join(x.itertext()) for x in c.iter('codeline')), 'cpp') + '<p>'
        elif c.tag == 'para':
            inner = f'<p>{inner}</p>'
        elif c.tag == 'simplesect' and c.get('kind') == 'warning':
            inner = f'</p><div class="warn"><strong>Careful.</strong> {re.sub("</?p>", "", inner)}</div><p>'
        elif c.tag in ('parameterlist', 'simplesect'):
            inner = ''
        elif c.tag not in ('ulink', 'sp', 'emphasis', 'linebreak', 'ndash', 'mdash'):
            sys.exit(f'docs/site/build.py does not know <{c.tag}> in comments yet')
        out += inner + esc(c.tail or '', quote=False)
    out = re.sub(r'\bdocs/([\w-]+)\.md', lambda m: f'<a href="{m[1]}.html">{dict(START + GUIDES)[m[1]]}</a>', out)
    return re.sub(r'<p>\s*</p>', '', out)


def plain(e):
    return re.sub(r'\s+', ' ', ''.join(e.itertext())).strip() if e is not None else ''


def inside(e):
    """the same without the paragraph around it, for table cells and one-line texts"""
    return re.sub(r'</?p>', ' ', words(e)).strip()


def load(kind_id):
    return ET.parse(XML / f'{kind_id}.xml').getroot().find('compounddef')


def signature(m):
    name = m.findtext('name')
    result = plain(m.find('type'))
    args = [(plain(p.find('type')), p.findtext('declname') or '', p.findtext('array') or '') for p in m.findall('param')]
    if m.get('kind') == 'typedef':
        text = plain(m.find('definition'))
        fn = re.match(r'typedef (.*?)\(\*\)\s*(\w+)\s*(\(.*)', text)
        return f'typedef {fn[1]}(*{fn[2]}){fn[3]};' if fn else re.sub(r'([*&]) (\w)', r'\1\2', text) + ';'
    if m.get('kind') == 'define':
        return f'#define {name} {plain(m.find("initializer"))}'
    joined = [re.sub(r'([*&]) (\w)', r'\1\2', f'{t} {n}{a}'.strip()) for t, n, a in args] or (['void'] if not name[0].isupper() else [])
    head = re.sub(r'([*&]) (\w)', r'\1\2', f'{result} {name}'.strip())
    one = f'{head}({", ".join(joined)});'
    return one if len(one) < 84 else f'{head}(\n    ' + ',\n    '.join(joined) + ');'


def entry(m, where, page):
    name, kind = m.findtext('name'), m.get('kind')
    detail = m.find('detaileddescription')
    out = [f'<section class="entry" id="{links[m.get("id")].split("#")[1]}"><h3>{name}{"()" if kind == "function" else ""}</h3>']
    if kind != 'enum':
        out.append(f'<div class="code sig"><pre><code>{code(signature(m), "text" if kind == "define" else "cpp")}</code></pre></div>')
    out.append(words(m.find('briefdescription')) + words(detail))
    params = [(plain(p.find('parameternamelist/parametername')), inside(p.find('parameterdescription'))) for p in detail.iter('parameteritem')]
    result = [inside(s) for s in detail.iter('simplesect') if s.get('kind') == 'return']
    rows = [f'<dt><code>{n}</code></dt><dd>{t}</dd>' for n, t in params] + [f'<dt>Returns</dt><dd>{t}</dd>' for t in result]
    if rows:
        out.append(f'<dl class="params">{"".join(rows)}</dl>')
    if kind == 'enum':
        value, rows = -1, []
        for v in m.findall('enumvalue'):
            given = plain(v.find('initializer')).lstrip('= ')
            value = (int(given, 0) if re.fullmatch(r'-?\w+', given) else given) if given else value + 1        # or a sum: shown as it is
            search.append([v.findtext('name'), links[v.get('id')], where, plain(v.find('briefdescription'))])
            rows.append((v.findtext('name'), given or value, inside(v.find('briefdescription')) + inside(v.find('detaileddescription'))))
        if any(r[2] for r in rows):
            out.append('<div class="wide"><table><tbody>' + ''.join(f'<tr id="{n}"><td><code>{n}</code></td><td class="n">{x}</td><td>{t}</td></tr>' for n, x, t in rows) + '</tbody></table></div>')
        else:
            out.append('<ul class="names">' + ''.join(f'<li id="{n}"><code>{n}</code> <span>{x}</span></li>' for n, x, t in rows) + '</ul>')
    search.append([name, f'{page}#{links[m.get("id")].split("#")[1]}', where, plain(m.find('briefdescription'))])
    return ''.join(out) + '</section>'


def fields(c, where, page):
    name = c.findtext('compoundname').split('::')[-1]
    out = [f'<section class="entry" id="{name}"><h3>{name}</h3>', words(c.find('briefdescription')) + words(c.find('detaileddescription'))]
    search.append([name, f'{page}#{name}', where, plain(c.find('briefdescription'))])
    members = [m for s in c.findall('sectiondef') if s.get('kind') == 'public-attrib' for m in s.findall('memberdef')]
    if members:
        out.append('<div class="wide"><table><tbody>')
        for m in members:
            text = inside(m.find('briefdescription')) + ' ' + inside(m.find('detaileddescription'))
            search.append([f'{name}.{m.findtext("name")}', links[m.get('id')], where, re.sub(r'<[^>]+>', '', html.unescape(text)).strip()])
            out.append(f'<tr id="{links[m.get("id")].split("#")[1]}"><td><code>{m.findtext("name")}</code></td><td class="t"><code>{plain(m.find("type"))}{esc(m.findtext("argsstring") or "")}</code></td><td>{text}</td></tr>')
        out.append('</tbody></table></div>')
    out.append('</section>')
    methods = [entry(m, where, page) for s in c.findall('sectiondef') if s.get('kind') == 'public-func' for m in s.findall('memberdef')]
    return ''.join(out + methods)


def register():
    """decide the address of everything in the API"""
    for h in XML.glob('*_8h.xml'):
        links[h.stem] = f'{GITHUB}/blob/main/sdk/include/synkit/{load(h.stem).findtext("compoundname")}'
    for g in API:
        page, c, used = f'api-{g}.html', load(f'group__api__{g}'), set()
        links[c.get('id')] = page

        def add(ident, name, known=True):
            at = name
            while at in used:
                at += '-1'
            used.add(at)
            links[ident] = f'{page}#{at}'
            if known:
                names.setdefault(name, links[ident])
        for i in c.findall('innerclass'):
            s = load(i.get('refid'))
            add(i.get('refid'), s.findtext('compoundname').split('::')[-1])
            for m in s.iter('memberdef'):
                if m.get('prot') == 'public':
                    add(m.get('id'), f'{s.findtext("compoundname").split("::")[-1]}-{m.findtext("name")}' if m.get('kind') == 'variable' else m.findtext('name'), False)
        for m in c.iter('memberdef'):
            add(m.get('id'), m.findtext('name'))
            for v in m.findall('enumvalue'):
                add(v.get('id'), v.findtext('name'))


def api_page(g):
    c, page = load(f'group__api__{g}'), f'api-{g}.html'
    title = c.findtext('title')
    header = c.find('location') if c.find('location') is not None else next(c.iter('location'), None)
    if header is None:
        header = load(c.find('innerclass').get('refid')).find('location')
    header = header.get('file')
    search.append([title, page, 'C and C++', plain(c.find('briefdescription'))])
    parts, heads = [], []

    def part(name, content):
        if content:
            heads.append((2, name, slug(name)))
            parts.append(f'<h2 id="{slug(name)}">{name}</h2>' + ''.join(content))
    get = lambda *kinds: [m for s in c.findall('sectiondef') for m in s.findall('memberdef') if m.get('kind') in kinds]
    functions = get('function')
    classes = [load(i.get('refid')) for i in c.findall('innerclass')]
    listing = ''.join(f'<tr><td><a href="{links[m.get("id")]}"><code>{m.findtext("name")}()</code></a></td><td>{inside(m.find("briefdescription"))}</td></tr>' for m in functions)
    intro = (f'<h1>{title}</h1><p class="lead">{inside(c.find("briefdescription"))}</p><p><code>#include &lt;{header}&gt;</code></p>' + words(c.find('detaileddescription'))
             + (f'<div class="wide"><table class="index"><tbody>{listing}</tbody></table></div>' if len(functions) > 1 else ''))
    part('Functions', [entry(m, title, page) for m in functions])
    part('Types', [fields(s, title, page) for s in classes] + [entry(m, title, page) for m in get('typedef')])
    part('Values', [entry(m, title, page) for m in get('enum', 'define')])
    toc = []
    for h, p in zip(heads, parts):
        toc.append(h)
        toc += [(3, t, i) for i, t in re.findall(r'<section class="entry" id="([^"]+)"><h3>([^<]+)', p)]
    return title, intro + ''.join(parts), toc


# ---- pages ----------------------------------------------------------------------------------------------------------------------
def shell(title, body, address, home=False):
    text = (HERE / 'page.html').read_text(encoding='utf-8')
    here = lambda a: ' aria-current="page"' if a == address else ''
    item = lambda a, t: f'<li><a href="{a}"{here(a)}>{t}</a></li>'
    groups = [('Start', [item(f'{k}.html', t) for k, t in START]), ('Guides', [item(f'{k}.html', t) for k, t in GUIDES]),
              ('Examples', [item(f'example-{k}.html', v[0]) for k, v in EXAMPLES.items()]),
              ('C and C++', [item(f'api-{g}.html', load(f'group__api__{g}').findtext('title')) for g in API])]
    nav = ''.join(f'<h2>{t}</h2><ul>{"".join(i)}</ul>' for t, i in groups)
    for key, value in {'TITLE': esc(title), 'NAV': nav, 'BODY': body, 'CLASS': 'home' if home else 'doc', 'GITHUB': GITHUB, 'VERSION': VERSION}.items():
        text = text.replace('{{' + key + '}}', value)
    (OUT / address).write_text(text, encoding='utf-8')


def doc(title, body, toc, address, source=None):
    items = ''.join(f'<li class="l{n}"><a href="#{i}">{t}</a></li>' for n, t, i in toc if n in (2, 3))
    side = f'<nav class="toc" aria-label="On this page"><h2>On this page</h2><ul>{items}</ul></nav>' if len([t for t in toc if t[0] > 1]) > 1 else ''
    edit = f'<p class="source"><a href="{GITHUB}/blob/main/{source}">Source of this page</a></p>' if source else ''
    shell(f'{title} - synkit3', f'<main><article>{body}{edit}</article>{side}</main>', address)


def signal_page():
    rows = [line.split() for line in (ROOT / 'docs/signal-names.txt').read_text().splitlines() if line[0] != '#']
    body = (f'<h1>List of all signals</h1><p class="lead">{len(rows):,} names for <a href="{names["synkit_signal"]}"><code>synkit_signal()</code></a> and '
            '<a href="qml.html#watch"><code>car.watch()</code></a>, and the CAN messages they come in.</p>'
            '<p>No car sends all of them, and nobody has written down what they mean. <a href="signals.html">Car signals by name</a> says how to find out.</p>'
            '<div class="filter"><input id="filter" type="search" placeholder="Words of a name, or a CAN message: tire press, door, 3B4" aria-label="Filter the signals" autocomplete="off">'
            f'<p id="count" role="status">{len(rows):,} signals</p></div>'
            '<table id="signals"><thead><tr><th>Name</th><th>CAN message</th></tr></thead><tbody>'
            + ''.join(f'<tr id="{n}"><td><code>{n}</code></td><td><code>{" ".join(ids)}</code></td></tr>' for n, *ids in rows) + '</tbody></table>')
    doc('List of all signals', body, [], 'signal-names.html', 'docs/signal-names.txt')
    search.append(['List of all signals', 'signal-names.html', 'Guide', 'door, tire, light, fuel, engine, climate'])
    search.extend([n, f'signal-names.html#{n}', 'Signal', 'CAN message ' + ' '.join(ids)] for n, *ids in rows)


def check():
    """every link inside the website must lead somewhere"""
    pages = {p.name: p.read_text(encoding='utf-8') for p in OUT.glob('*.html')}
    ids = {n: re.findall(r'\sid="([^"]+)"', t) for n, t in pages.items()}
    bad = [f'{n}: id {i} twice' for n, l in ids.items() for i in set(l) if l.count(i) > 1]
    for n, t in pages.items():
        for url in re.findall(r'(?:href|src)="([^"]+)"', t):
            if re.match(r'\w+:', url):
                continue
            f, _, a = url.partition('#')
            f = f or n
            if not (OUT / f).is_file() or (a and a not in ids.get(f, ())):
                bad.append(f'{n}: {url} leads nowhere')
    if bad:
        sys.exit('\n'.join(bad))
    return len(pages)


def main():
    shutil.rmtree(ROOT / 'build/doxygen', ignore_errors=True)
    shutil.rmtree(OUT, ignore_errors=True)
    (ROOT / 'build/doxygen').mkdir(parents=True)
    subprocess.run(['doxygen', 'docs/site/Doxyfile'], cwd=ROOT, check=True)
    shutil.copytree(HERE / 'pictures', OUT / 'pictures')
    for f in ('style.css', 'site.js'):
        shutil.copy(HERE / f, OUT / f)
    register()
    for key, title in START + GUIDES:
        if key == 'signal-names':
            continue
        source = ROOT / f'docs/{key}.md'
        body, heads = markdown(source.read_text(encoding='utf-8'), source.parent)
        doc(title, body, heads[1:], f'{key}.html', f'docs/{key}.md')
        search.append([title, f'{key}.html', 'Guide', ''])
        search.extend([t, f'{key}.html#{i}', title, ''] for n, t, i in heads[1:])
    for key, (title, text, picture) in EXAMPLES.items():
        folder = ROOT / 'examples' / key
        body = f'<h1>{title}</h1><p class="lead">{esc(text)}</p>'
        body += f'<div class="screen"><img src="pictures/{picture}" alt="The {key} example running" width="800" height="480"></div>' if picture else ''
        toc = []
        if (folder / 'README.md').exists():
            more, toc = markdown((folder / 'README.md').read_text(encoding='utf-8').split('\n', 1)[1], folder)
            body += more
        else:
            body += block(f'synkit run examples/{key}', 'bash')
        for f in sorted(folder.glob('files/*')) + sorted(folder.glob('src/*')):
            name = f.relative_to(folder).as_posix()
            toc.append((2, name, slug(name)))
            body += f'<h2 id="{slug(name)}">{name}</h2>' + block(f.read_text(encoding='utf-8'), {'.qml': 'qml', '.c': 'c'}.get(f.suffix, 'cpp'))
        doc(title, body, toc, f'example-{key}.html', f'examples/{key}')
        search.append([title, f'example-{key}.html', 'Example', text])
    signal_page()
    for g in API:
        title, body, toc = api_page(g)
        doc(title, body, toc, f'api-{g}.html')
    home = (HERE / 'home.html').read_text(encoding='utf-8')
    home = re.sub(r'<pre data-lang="(\w+)">(.*?)</pre>', lambda m: block(html.unescape(m[2]), m[1]), home, flags=re.S)
    shell('synkit3: write your own apps for Ford SYNC 3', home.replace('{{GITHUB}}', GITHUB).replace('{{VERSION}}', VERSION), 'index.html', home=True)
    (OUT / 'search.json').write_text(json.dumps(search, ensure_ascii=False, separators=(',', ':')), encoding='utf-8')
    print(f'{check()} pages, {len(search)} search entries: {OUT}/index.html')


if __name__ == '__main__':
    main()
