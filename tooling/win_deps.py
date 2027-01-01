#!/usr/bin/env python3
"""Build a static Win64 dependency prefix with the MinGW-w64 UCRT toolchain."""
from pathlib import Path
import concurrent.futures
import hashlib, os, shutil, subprocess, sys, tarfile
root = Path(__file__).resolve().parents[1]
win = root / 'work/win64'
prefix = win / 'prefix'
src = win / 'src'
build = win / 'build'
triplet = 'x86_64-w64-mingw32-'
archives = {
 'SDL2': ('https://www.libsdl.org/release/SDL2-2.32.10.tar.gz','5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165'),
 'ogg': ('https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.gz','0eb4b4b9420a0f51db142ba3f9c64b333f826532dc0f48c6410ae51f4799b664'),
 'opus': ('https://github.com/xiph/opus/releases/download/v1.5.2/opus-1.5.2.tar.gz','65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1'),
 'opusfile': ('https://downloads.xiph.org/releases/opus/opusfile-0.12.tar.gz','118d8601c12dd6a44f52423e68ca9083cc9f2bfe72da7a8c1acb22a80ae3550b'),
 'xz': ('https://github.com/tukaani-project/xz/releases/download/v5.8.2/xz-5.8.2.tar.xz','890966ec3f5d5cc151077879e157c0593500a522f413ac50ba26d22a9a145214'),
 'freetype': ('https://download.savannah.gnu.org/releases/freetype/freetype-2.14.1.tar.xz','32427e8c471ac095853212a37aef816c60b42052d4d9e48230bab3bdf2936ccc'),
 'png': ('https://download.sourceforge.net/libpng/libpng-1.6.54.tar.xz','01c9d8a303c941ec2c511c14312a3b1d36cedb41e2f5168ccdaa85d53b887805'),
 'zlib': ('https://zlib.net/fossils/zlib-1.3.1.tar.gz','9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23'),
}
def folder(key):
    return src / archives[key][0].split('/')[-1].split('.tar.')[0]

def extract(key):
    url, digest = archives[key]
    target = src / url.split('/')[-1]
    if not target.exists():
        subprocess.run(['curl','-fLsS','--proto','=https','--proto-redir','=https','--retry','3',
                        url,'-o',str(target)+'.download'],check=True)
        Path(str(target)+'.download').replace(target)
    if hashlib.sha256(target.read_bytes()).hexdigest() != digest:
        raise RuntimeError(f'Unexpected checksum for {target}')
    if not folder(key).exists():
        with tarfile.open(target) as tar:
            tar.extractall(src, filter='data')

def make(key, *options):
    log = win / (key+'.log')
    print('Building', key, flush=True)
    with log.open('w') as stream:
        def run(*cmd):
            subprocess.run(cmd, check=True, stdout=stream, stderr=subprocess.STDOUT)
        try:
            run('cmake','-G','Ninja','-S',folder(key),'-B',build/key,
                '-DCMAKE_SYSTEM_NAME=Windows','-DCMAKE_SYSTEM_PROCESSOR=x86_64',
                '-DCMAKE_C_COMPILER='+triplet+'gcc','-DCMAKE_CXX_COMPILER='+triplet+'g++',
                '-DCMAKE_RC_COMPILER='+triplet+'windres','-DCMAKE_POLICY_VERSION_MINIMUM=3.5',
                '-DCMAKE_BUILD_TYPE=MinSizeRel','-DCMAKE_C_FLAGS=-ffunction-sections -fdata-sections',
                '-DCMAKE_INSTALL_PREFIX='+str(prefix),'-DCMAKE_INSTALL_LIBDIR=lib',
                '-DCMAKE_FIND_ROOT_PATH='+str(prefix),'-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY',
                '-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY','-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY',
                '-DBUILD_TESTING=OFF','-DBUILD_SHARED_LIBS=OFF', *['-D'+o for o in options])
            run('cmake','--build',build/key,'-j','4')
            run('cmake','--install',build/key)
        except subprocess.CalledProcessError:
            print(log.read_text()[-900:], file=sys.stderr)
            raise

def image_libs():
    make('zlib','ZLIB_BUILD_EXAMPLES=OFF')
    shutil.copyfile(prefix/'lib/libzlibstatic.a',prefix/'lib/libz.a')
    make('png','PNG_TESTS=OFF','PNG_SHARED=OFF','PNG_STATIC=ON','PNG_TOOLS=OFF',
         'ZLIB_INCLUDE_DIR='+str(prefix/'include'),'ZLIB_LIBRARY='+str(prefix/'lib/libz.a'))

def opus_libs():
    make('ogg','INSTALL_DOCS=OFF')
    make('opus',f'CMAKE_C_FLAGS=-ffunction-sections -fdata-sections -ffile-prefix-map={src}=vendor','OPUS_BUILD_TESTING=OFF','OPUS_BUILD_PROGRAMS=OFF','OPUS_BUILD_SHARED_LIBRARY=OFF')
    d=build/'opusfile'
    d.mkdir(exist_ok=True)
    inc=prefix/'include'
    shutil.copy2(folder('opusfile')/'include/opusfile.h', inc/'opus/opusfile.h')
    objects=[]
    for stem in ('info','internal','opusfile','stream'):
        obj=d/(stem+'.o')
        subprocess.run([triplet+'gcc','-Os','-ffunction-sections','-fdata-sections','-I'+str(inc),
                        '-I'+str(inc/'opus'),'-c',folder('opusfile')/('src/'+stem+'.c'),'-o',obj],check=True)
        objects.append(obj)
    subprocess.run([triplet+'ar','rcs',prefix/'lib/libopusfile.a',*objects],check=True)

def sdl_lib():
    make('SDL2','SDL_STATIC=ON','SDL_SHARED=OFF','SDL_TEST=OFF','SDL_TESTS=OFF',
         'SDL2_DISABLE_SDL2MAIN=ON','SDL_JOYSTICK=ON','SDL_DIRECTX=ON','SDL_XINPUT=ON','SDL_HAPTIC=OFF','SDL_SENSOR=OFF',
         'SDL_HIDAPI=ON','SDL_HIDAPI_LIBUSB=OFF','SDL_RENDER=OFF','SDL_RENDER_D3D=OFF','SDL_VULKAN=OFF',
         'SDL_OPENGLES=OFF','SDL_DYNAPI=OFF','SDL_OFFSCREEN=OFF')

def media_libs():
    make('freetype','FT_DISABLE_ZLIB=ON','FT_DISABLE_BZIP2=ON','FT_DISABLE_PNG=ON',
         'FT_DISABLE_HARFBUZZ=ON','FT_DISABLE_BROTLI=ON')
    make('xz','XZ_TOOL_XZ=OFF','XZ_TOOL_XZDEC=OFF','XZ_TOOL_LZMADEC=OFF','XZ_TOOL_LZMAINFO=OFF',
         'XZ_DOC=OFF','XZ_NLS=OFF','XZ_SMALL=ON','XZ_EXTERNAL_SHA256=OFF')

if __name__ == '__main__':
    for directory in (prefix/'include',src,build,win/'tmp',win/'cache'):
        directory.mkdir(parents=True,exist_ok=True)
    os.environ.update(TMPDIR=str(win/'tmp'),XDG_CACHE_HOME=str(win/'cache'),PKG_CONFIG_LIBDIR=str(prefix/'lib/pkgconfig'))
    shutil.copytree(os.environ.get('GLM_DIR', '/usr/include/glm'),prefix/'include/glm',dirs_exist_ok=True)
    for name in archives:
        extract(name)
    jobs={'sdl':sdl_lib, 'audio':opus_libs, 'png':image_libs, 'media':media_libs}
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results=[pool.submit(jobs[name]) for name in (sys.argv[1:] or jobs)]
        for job in results:
            job.result()
    (win/'dependencies.stamp').touch()
