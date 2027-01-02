#!/usr/bin/env python3
"""Package the stand-alone Windows game with its guide, credits and licence notices."""
from pathlib import Path
import os
import re
import sys
from zipfile import ZIP_DEFLATED, ZipFile

from win_deps import folder, root, triplet

out = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / 'outputs'
exe = out / 'Slipstream.exe'
target = exe.with_name('Slipstream-Windows-x86_64.zip')
temporary = target.with_suffix('.tmp')
guide = (root / 'README.md').read_text(encoding='utf-8').split('## Separate Rookfall edition')[0]
guide = re.sub(r'!\[[^]]+\]\(docs/[^)]+\)\n\n|On Linux, extract .+?\n\n| On Linux, saves .+?\n', '\n', guide)
guide = guide.replace('Windows and Linux x86-64', 'Windows x86-64').replace('./Slipstream --seed', 'Slipstream.exe --seed')
guide = re.sub(r'\n{3,}', '\n\n', guide).strip() + '\n'
credits = (
    *(p.relative_to(root).as_posix() for folder in ('audio', 'band')
      for p in sorted((root / 'assets' / folder).glob('*.txt'))),
    'assets/THREATS.txt', 'assets/TRANSPORT.txt', 'assets/RUNNER.txt',
    'assets/Barlow-LICENSE', 'assets/Plex-LICENSE', 'tooling/telemetry/README.md', 'tooling/preview.md',
    'tooling/steamvr.md', 'tooling/android/quest/Quest-2.md',
)
toolchain = Path(os.environ.get('WIN_TOOLCHAIN_ROOT', '/usr'))
licenses = toolchain / 'share/licenses'
notices = {
    'SDL2': folder('SDL2') / 'LICENSE.txt',
    'freetype': folder('freetype') / 'docs/FTL.TXT',
    'freetype-bdf': folder('freetype') / 'src/bdf/README',
    'freetype-pcf': folder('freetype') / 'src/pcf/README',
    'libpng': folder('png') / 'LICENSE',
    'zlib': folder('zlib') / 'LICENSE',
    'liblzma': folder('xz') / 'COPYING.0BSD',
    'ogg': folder('ogg') / 'COPYING',
    'opus': folder('opus') / 'COPYING',
    'opusfile': folder('opusfile') / 'COPYING',
    'glm': Path(os.environ.get('GLM_LICENSE', licenses / 'glm/copying.txt')),
    'MinGW-runtime': licenses / 'mingw-w64-crt/COPYING.MinGW-w64-runtime.txt',
    'MinGW-w64': licenses / 'mingw-w64-crt/COPYING.MinGW-w64.txt',
}
if os.environ.get('LLVM_MINGW_ROOT'):
    toolchain = Path(os.environ['LLVM_MINGW_ROOT'])
    notices['LLVM'] = toolchain / 'LICENSE.TXT'
else:
    notices['GCC-runtime-exception'] = licenses / 'libgcc/RUNTIME.LIBRARY.EXCEPTION'
    notices['GPL-3.0'] = licenses / 'spdx/GPL-3.0-only.txt'
guide += ('\nPortions of this software are copyright © 2025 The FreeType Project '
          '(www.freetype.org). All rights reserved.\n')
threads = (toolchain / triplet.rstrip('-') / 'include/pthread.h').read_bytes()
ft_hash = (folder('freetype') / 'src/base/fthash.c').read_bytes()

with ZipFile(temporary, 'w', ZIP_DEFLATED, compresslevel=9) as archive:
    archive.write(exe, 'Slipstream/Slipstream.exe')
    archive.writestr('Slipstream/README.md', guide)
    for name in credits:
        archive.write(root / name, 'Slipstream/' + name)
    for name, file in notices.items():
        archive.write(file, f'Slipstream/licenses/{name}.txt')
    archive.writestr('Slipstream/licenses/winpthreads.txt', threads[:threads.index(b'#ifndef WIN_PTHREADS_H')])
    archive.writestr('Slipstream/licenses/freetype-hash.txt', ft_hash[:ft_hash.index(b'#include')])

with ZipFile(temporary) as archive:
    if archive.testzip() or archive.read('Slipstream/Slipstream.exe') != exe.read_bytes():
        raise ValueError('Windows archive verification failed')
    for link in re.findall(r'\]\(((?:assets|tooling|docs)/[^)]+)\)', guide):
        archive.getinfo('Slipstream/' + link)
temporary.replace(target)
print(f'{target.name}  {target.stat().st_size:,} bytes')
