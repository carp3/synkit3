#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Doxygen reads the guides and headers through this (see Doxyfile). The files themselves stay as GitHub and an editor show them
best; here links to files of the repository become links to pages of the website, and each guide gets a short address."""
import re, sys
from pathlib import Path

path = Path(sys.argv[1])
text = path.read_text(encoding='utf-8')
page = lambda stem: 'guide_' + stem.replace('-', '_')
if path.suffix == '.md':
    if path.name != 'README.md':
        text = re.sub(r'\A# (.*)', lambda m: f'# {m[1]} {{#{page(path.stem)}}}', text)
    text = re.sub(r'\[([^\]]*)\]\((?:\.\./)?examples/(\w+)/\)', r'@ref example_\2 "\1"', text)
    text = re.sub(r'\[([^\]]*)\]\((?:docs/)?([\w-]+)\.md\)',
                  lambda m: f'@ref {page(m[2])}' + ('' if m[1].endswith('.md') else f' "{m[1]}"'), text)
    text = re.sub(r'\[([^\]]*)\]\(((?:LICENSE|NOTICE)[\w.-]*)\)', r'<a href="\2">\1</a>', text)
elif path.suffix == '.h':
    text = re.sub(r'\bdocs/([\w-]+)\.md', lambda m: f'@ref {page(m[1])}', text)
sys.stdout.reconfigure(encoding='utf-8')
sys.stdout.write(text)
