#!/usr/bin/env python3
"""Build Android SDL, image, font and audio libraries outside the source tree."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
import shutil
import subprocess as sp
import sys
import tarfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tooling'))
from win_deps import archives  # Shared upstream versions and SHA-256 digests.

out = Path(os.environ["ANDROID_OUT"]).resolve()
ndk = Path(os.environ["ANDROID_NDK_HOME"]).resolve()
rook = Path(os.environ["ROOK_ROOT"]).resolve()
src, build, prefix = out / 'downloads', out / 'build', out / 'prefix'
for folder in (src, build, prefix / 'include'):
    folder.mkdir(parents=True, exist_ok=True)

def unpack(name):
    url, digest = archives[name]
    archive = src / url.rsplit('/', 1)[1]
    if not archive.exists():
        local = Path(os.getenv('ANDROID_ARCHIVES', root / 'work/win64/src')) / archive.name
        if local.is_file():
            shutil.copyfile(local, archive)
        else:
            part = archive.with_suffix('.part')
            sp.run(['curl', '--fail', '--location', '--retry', '3', '--proto', '=https',
                    '--proto-redir', '=https', '-o', part, url], check=True)
            part.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError(f'Bad checksum for {archive}')
    folder = src / archive.name.split('.tar.')[0]
    if not (folder / 'CMakeLists.txt').is_file() and name not in ('ogg', 'opus', 'opusfile'):
        with tarfile.open(archive) as tar:
            tar.extractall(src, filter='data')
    return folder

def dependency(name):
    options = {
        'SDL2': ['SDL_STATIC=OFF','SDL_SHARED=ON','SDL_TEST=OFF','SDL_TESTS=OFF',
                 'SDL2_DISABLE_SDL2MAIN=ON','SDL_VULKAN=OFF','SDL_DYNAPI=OFF'],
        'png': ['PNG_TESTS=OFF','PNG_SHARED=OFF','PNG_STATIC=ON','PNG_TOOLS=OFF'],
        'freetype': ['FT_DISABLE_ZLIB=ON','FT_DISABLE_BZIP2=ON','FT_DISABLE_PNG=ON',
                     'FT_DISABLE_HARFBUZZ=ON','FT_DISABLE_BROTLI=ON'],
        'xz': ['XZ_TOOL_XZ=OFF','XZ_TOOL_XZDEC=OFF','XZ_TOOL_LZMADEC=OFF',
               'XZ_TOOL_LZMAINFO=OFF',
               # Static aircraft decoders run before liblzma's constructors on
               # Android, so use precomputed CRC tables instead of XZ_SMALL.
               'XZ_DOC=OFF','XZ_NLS=OFF','XZ_SMALL=OFF','XZ_ARM64_CRC32=OFF',
               'XZ_CLMUL_CRC=OFF','XZ_EXTERNAL_SHA256=OFF'],
        'audio': []
    }
    log = build / f'{name}.log'
    with log.open('w') as stream:
        def run(*cmd):
            sp.run(cmd, check=True, stdout=stream, stderr=sp.STDOUT)
        output = build / name
        source = rook / 'ports/audio' if name == 'audio' else unpack(name)
        if name == 'audio':
            for key in ('ogg','opus','opusfile'):
                unpack(key)
        try:
            run('cmake', '-S', source, '-B', output, '-G', 'Ninja',
                '-DCMAKE_TOOLCHAIN_FILE=' + str(ndk / 'build/cmake/android.toolchain.cmake'),
                '-DANDROID_ABI=' + os.getenv('ANDROID_ABI', 'arm64-v8a'),'-DANDROID_PLATFORM=android-26',
                '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON','-DCMAKE_BUILD_TYPE=Release',
                '-DCMAKE_POLICY_VERSION_MINIMUM=3.5','-DCMAKE_POSITION_INDEPENDENT_CODE=ON',
                '-DBUILD_SHARED_LIBS=OFF','-DBUILD_TESTING=OFF',
                '-DCMAKE_INSTALL_PREFIX=' + str(prefix), *['-D'+o for o in options[name]])
            run('cmake', '--build', output, '--parallel', os.getenv('LIB_JOBS','4'),
                *(['--target', 'rook_opusfile'] if name == 'audio' else []))
            run('cmake', '--install', output,
                *(['--component', 'rook-audio'] if name == 'audio' else []))
            print(name, 'ready', flush=True)
        except sp.CalledProcessError:
            print(log.read_text()[-2000:], file=sys.stderr)
            raise

if __name__ == '__main__':
    os.environ['ROOK_AUDIO_ARCHIVES'] = str(src)
    os.environ['PKG_CONFIG_LIBDIR'] = str(prefix / 'lib/pkgconfig')
    if not (prefix/'include/glm/glm.hpp').exists():
        shutil.copytree(os.getenv('GLM_DIR', '/usr/include/glm'), prefix/'include/glm', dirs_exist_ok=True)
    with ThreadPoolExecutor(max_workers=5) as pool:
        list(pool.map(dependency, sys.argv[1:] or ['SDL2','png','freetype','xz','audio']))
