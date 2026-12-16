"""Recompile the game against the Linux runtime shipped with AISLE 0."""
import concurrent.futures
import os
from pathlib import Path
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[1]


def compile_game(game, work):
    # Keep compiler I/O on the native filesystem, including under WSL.
    code = work / "source"
    code.mkdir()
    for glob in ("*.cpp", "*.hpp", "*.h"):
        for path in ROOT.glob(glob):
            shutil.copyfile(path, code / path.name)
    shutil.copytree(ROOT / "OpenGL_dev_libs/include/glm", code / "glm")
    flags = ["-O2", "-std=c++17", "-DNDEBUG", "-DGLFW_INCLUDE_NONE",
             "-DAISLE_LINUX_RELEASE", "-I."]
    headers = ("FAudio.h", "GL/gl.h", "GL/glew.h", "GL/glu.h", "GLFW/glfw3.h")
    if not all((Path("/usr/include") / name).exists() for name in headers):
        # Download headers locally without changing installed packages.
        subprocess.run(["apt-get", "download", "libfaudio-dev", "libgl-dev", "libglew-dev",
                        "libglu1-mesa-dev", "libglfw3-dev", "libx11-dev"], cwd=work, check=True)
        for package in work.glob("*.deb"):
            subprocess.run(["dpkg-deb", "-x", package, work / "deps"], check=True)
        flags += ["-I../deps/usr/include"]

    def compile_one(source):
        subprocess.run(["g++", *flags, "-c", source.name], cwd=code, check=True)

    sources = sorted(code.glob("*.cpp"))
    with concurrent.futures.ThreadPoolExecutor(min(os.cpu_count() or 1, 4)) as pool:
        list(pool.map(compile_one, sources))
    libs = game / "usr/lib"
    subprocess.run(["g++", "-s", "-static-libstdc++", "-static-libgcc",
                    *(src.with_suffix(".o").name for src in sources), f"-L{libs}",
                    f"-Wl,-rpath-link,{libs}", "-l:libglfw.so.3", "-l:libGLEW.so.2.2",
                    "-l:libGL.so.1", "-l:libFAudio.so.0", "-pthread", "-o",
                    game / "usr/bin/aisle0"], cwd=code, check=True)

    for name in ("models", "skybox", "shaders"):
        shutil.rmtree(game / name)
        shutil.copytree(ROOT / name, game / name, ignore=shutil.ignore_patterns(
            "*.[sS][aA][vV]*", "*.[cC][fF][gG]*", "*.tmp", "*.bak", "Thumbs.db", ".DS_Store"))
