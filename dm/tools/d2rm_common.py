#!/usr/bin/env python3
"""Shared helpers for Android imports and legacy shell packing."""
import filecmp, os, runpy, shutil, subprocess, sys, time, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.environ.get('DM_ROOT') or os.path.expanduser('~/dm-work'))
PY = sys.executable
WINLF = os.path.join(HERE, 'winlf')
runpy.run_path(os.path.join(WINLF, 'sitecustomize.py'))
MODS = ['main', 'sdk']
XLATE_IN_SHELL = 'Tools/dmsh_xlate/'


def say(s): print('[%s] %s' % (time.strftime('%H:%M:%S'), s), flush=True)

def mark(name):
    """DM_STAGE_MARKS=1: print a machine-readable stage line for a controlling app (device preparation shows progress from it)."""
    if os.environ.get('DM_STAGE_MARKS'): print('DMSTAGE\t' + name, flush=True)

def die(s): sys.exit('[x] ' + s)   # 不用 ✗：中文 Windows 的控制台（GBK）打不出来，会在报错的地方再抛一个编码异常 | no ✗: the console of Chinese Windows (GBK) cannot print it, and would raise another encoding exception at the point of the error report

def run(cmd, env=None, cwd=None, log=None, what=None):
    e = dict(os.environ, DM_ROOT=ROOT, PYTHONUTF8='1', PYTHONPATH=os.pathsep.join(filter(None, [WINLF, os.environ.get('PYTHONPATH')]))); e.update(env or {})   # 子脚本一律按 UTF-8 读写与打印（Windows 缺省是本地编码，读我们的源文件、打 ✓ 都会出错） | child scripts always read, write and print in UTF-8 (the Windows default is the local encoding, and both reading our source files and printing ✓ would fail)
    r = subprocess.run(cmd, env=e, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if log: open(log, 'wb').write(r.stdout)
    if r.returncode: die('%s 没成功（退出码 %d）：%s%s' % (what or cmd[0], r.returncode, r.stdout.decode('utf-8', 'replace').strip().splitlines()[-1:] or '', '；完整输出 ' + log if log else ''))
    return r.stdout.decode('utf-8', 'replace')

def step(name, done, fn):
    if done(): say('%s：已有，跳过' % name); return
    t0 = time.time(); say(name); fn()
    if not done(): die('%s 做完了但没看到产物' % name)
    say('%s 完成（%d 秒）' % (name, time.time() - t0))

def read_shell(ipa):
    try: z = zipfile.ZipFile(ipa)
    except zipfile.BadZipFile: die('这个文件不是安装包（解不开）：%s' % ipa)
    apps = sorted({n.split('/')[1] for n in z.namelist() if n.startswith('Payload/') and n.count('/') >= 2 and n.split('/')[1].endswith('.app')})
    if len(apps) != 1: die('壳里的 App 不是恰好一个：%s' % apps)
    base = 'Payload/%s/' % apps[0]
    try:
        manifest = [l.strip() for l in z.read(base + 'dm/shell_manifest.txt').decode().splitlines() if l.strip()]
        info = dict(l.strip().split('=', 1) for l in z.read(base + 'dm/shell_info.txt').decode().splitlines() if '=' in l)
    except KeyError: die('这不是壳：里面没有 dm/shell_manifest.txt / dm/shell_info.txt（%s）' % ipa)
    exe = next((n for n in z.namelist() if n == base + apps[0][:-4]), None)
    return z, base, manifest, info, exe

def plat():   # 预编件的平台目录名（壳 zip 顶层 Tools/deswizzle/<平台>/） | platform directory name of the prebuilt parts (top-level Tools/deswizzle/<platform>/ of the shell zip)
    import platform
    m = platform.machine().lower()
    return ('win-' if os.name == 'nt' else 'macos-' if sys.platform == 'darwin' else 'linux-') + ('arm64' if m in ('arm64', 'aarch64') else 'x64')

def place_deswizzle(z):
    """预编的贴图解排布库（界面素材脚本 romfs_art.py / gen_widestash_art.py 用；S2Arm 的 Windows 包里没有 C 编译器）：壳 zip 顶层 Tools/deswizzle/<平台>/，
    取出来设 DM_DESWIZZLE_LIB（子进程都继承）。已设 DM_DESWIZZLE_LIB 就用它。→ 用上了返回 True；壳里没有这个平台的返回 False（调用方要求本机有 C 编译器现编）
    | The prebuilt texture deswizzle library (used by the interface-art scripts romfs_art.py / gen_widestash_art.py; the S2Arm Windows package has no C compiler): top-level Tools/deswizzle/<platform>/ of the shell zip,
    taken out and set as DM_DESWIZZLE_LIB (inherited by all child processes). An already set DM_DESWIZZLE_LIB is used as is. → True when one is in use; False when the shell has none for this platform (the caller then requires a local C compiler)"""
    if os.environ.get('DM_DESWIZZLE_LIB'): return True
    pre = 'Tools/deswizzle/%s/' % plat(); names = [n for n in z.namelist() if n.startswith(pre) and not n.endswith('/')]
    if not names: return False
    d = os.path.join(ROOT, 'build', 'tools', 'deswizzle', plat()); os.makedirs(d, exist_ok=True)
    for n in names:
        with open(os.path.join(d, os.path.basename(n)), 'wb') as o: o.write(z.read(n))
    lib = os.path.join(d, 'deswizzle.dll' if os.name == 'nt' else 'deswizzle.dylib' if sys.platform == 'darwin' else 'deswizzle.so')
    if not os.path.isfile(lib): return False
    os.environ['DM_DESWIZZLE_LIB'] = lib; say('贴图解排布库：用壳里预编的（%s）' % plat())
    return True

def game_layout(game):
    """S2Arm 解包目录（exefs/ romfs/ 小写）也认：游戏目录里没有 ExeFS/ 而有 exefs/、romfs/ 时（区分大小写的盘上），在工作目录下用软链摆成本工具要的形状，不拷文件
    | An S2Arm extraction (lower-case exefs/ romfs/) is accepted too: when the game directory has exefs/ and romfs/ but no ExeFS/ (on a case-sensitive volume), lay it out in the shape this tool wants with symlinks under the work directory, copying nothing"""
    if os.path.isdir(os.path.join(game, 'ExeFS')) or not (os.path.isdir(os.path.join(game, 'exefs')) and os.path.isdir(os.path.join(game, 'romfs'))):
        return game
    d = os.path.join(ROOT, 'build', 'pack', 'game'); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    for a, b in (('ExeFS', 'exefs'), ('RomFS', 'romfs')): os.symlink(os.path.join(game, b), os.path.join(d, a), target_is_directory=True)
    return d

def xlate_names(z):
    pre = XLATE_IN_SHELL + plat() + '/'
    names = [name for name in (z.namelist() if z else []) if name.startswith(pre) and not name.endswith('/')]
    if len(names) != len(set(names)):
        die('壳中的翻译工具含重复文件 / duplicate translator entry')
    for name in names:
        relative = name[len(pre):]
        if ('\\' in relative or ':' in relative or
                any(part in ('', '.', '..') for part in relative.split('/'))):
            die('壳中的翻译工具路径不安全 / unsafe translator entry: %s' % name)
    return names

def xlate_prebuilt(z):
    """壳里有没有这台机器能用的预编翻译工具（或 DM_XLATE_PREBUILT 指了一份） | Whether the shell carries a prebuilt translator this machine can use (or DM_XLATE_PREBUILT points at one)"""
    return bool(os.environ.get('DM_XLATE_PREBUILT', '').strip()) or bool(xlate_names(z))

def place_xlate(xl, z=None):
    """预编的着色器翻译工具：环境变量 DM_XLATE_PREBUILT=<目录>，或壳 zip 顶层 Tools/dmsh_xlate/<平台>/（出壳时 NativeAOT 预编的单文件，不进安装包；做包不需要 .NET）。
    放好返回 True；都没有返回 False，调用方用 .NET SDK 现编（开发者机器）
    | The prebuilt shader translator: DM_XLATE_PREBUILT=<directory>, or top-level Tools/dmsh_xlate/<platform>/ of the shell zip (a NativeAOT single file prebuilt with the shell, not put into the install package; packing needs no .NET).
    Returns True when placed; False when there is neither, and the caller builds it with the .NET SDK (developer machines)"""
    src = os.environ.get('DM_XLATE_PREBUILT', '').strip(); pre = XLATE_IN_SHELL + plat() + '/'
    names = xlate_names(z)
    if not src and not names: return False
    shutil.rmtree(xl, ignore_errors=True); os.makedirs(xl)
    if src: shutil.copytree(src, xl, dirs_exist_ok=True)
    else:
        for n in names:
            f = os.path.join(xl, n[len(pre):]); os.makedirs(os.path.dirname(f), exist_ok=True)
            with open(f, 'wb') as o: o.write(z.read(n))
    for e in ('dmsh_xlate', 'dmsh_xlate.exe'):
        if os.path.isfile(os.path.join(xl, e)): os.chmod(os.path.join(xl, e), 0o755)
    say('着色器翻译工具：用预编的（%s）' % (src or '壳里带的 ' + plat()))
    return True

def xlate_ready(xl, z=None):
    """着色器翻译工具放好了、而且就是这次该用的那份。有预编的（DM_XLATE_PREBUILT，或壳里这个平台的那份）时逐个文件比字节：换了壳、
    目录里还是旧壳留下的那份（例如 v2.3.1 的框架依赖版，要 .NET 才跑得起来，#299）就算没放好，place_xlate 会整个换掉。
    没有预编的（开发者机器用 .NET SDK 现编）照旧只看文件在不在
    | The shader translator is in place and is the one this run should use. With a prebuilt one (DM_XLATE_PREBUILT, or the shell's
    copy for this platform) every file is compared byte for byte: after a shell change, a copy left by the old shell (for example
    v2.3.1's framework-dependent one, which needs .NET to run, #299) does not count, and place_xlate replaces it whole. Without a
    prebuilt one (developer machines build it with the .NET SDK) only the file's presence counts, as before"""
    if not any(os.path.isfile(os.path.join(xl, e)) for e in ('dmsh_xlate', 'dmsh_xlate.exe')): return False
    src = os.environ.get('DM_XLATE_PREBUILT', '').strip()
    if src:
        for root, _, files in os.walk(src):
            for f in files:
                a = os.path.join(root, f); b = os.path.join(xl, os.path.relpath(a, src))
                if not os.path.isfile(b) or not filecmp.cmp(a, b, shallow=False): return False
        return True
    pre = XLATE_IN_SHELL + plat() + '/'
    for n in xlate_names(z):
        b = os.path.join(xl, n[len(pre):])
        if not os.path.isfile(b) or os.path.getsize(b) != z.getinfo(n).file_size: return False
        with open(b, 'rb') as f:
            if f.read() != z.read(n): return False
    return True
