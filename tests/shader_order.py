#!/usr/bin/env python3
"""Checks PsyCross's fragment shaders for what OpenGL ES leaves undefined,
without the game or a disc (the shader-order test, tests/CMakeLists.txt).

A GPU shades a pixel's fragments in quads of two by two and takes a
derivative (dFdx, dFdy, a texture's level of detail) from the quad's other
fragments. After one of them is discarded, or in a branch they do not all
take, GLSL ES leaves the derivative undefined: desktop drivers give
something sensible, a phone's may give anything (a mipmap's level wrong,
the far ground's textures warped or static along the fog's end). So, in
extern/PsyCross/src/render/PsyX_render.cpp:

- dFdx and dFdy appear only in GPU_DERIVATIVES, which every fragment
  main() using it has first, before meshCut() and anything else;
- the mipmapped copies (s_far) are read only by textureGrad, with those
  derivatives, never by a texture() that takes its own.

    tests/shader_order.py SOURCE
"""

import os
import re
import sys


def main():
    path = os.path.join(sys.argv[1], "extern", "PsyCross", "src", "render", "PsyX_render.cpp")
    with open(path) as f:
        lines = f.read().splitlines()
    failures = []

    # the GPU_DERIVATIVES definitions: the define and its continued lines
    inside = set()
    for i, line in enumerate(lines):
        if re.match(r"#\s*define GPU_DERIVATIVES\b", line):
            j = i
            while j < len(lines) and lines[j].rstrip().endswith("\\"):
                inside.add(j)
                j += 1
            inside.add(j)
    if not inside:
        failures.append("no GPU_DERIVATIVES")
    for i, line in enumerate(lines):
        if re.search(r"\bdF(dx|dy)\s*\(", line) and i not in inside:
            failures.append(f"line {i + 1}: a derivative outside GPU_DERIVATIVES: {line.strip()}")
        if re.search(r"\btexture(2D)?\s*\(\s*s_far\b", line):
            failures.append(f"line {i + 1}: s_far read with its own derivatives: {line.strip()}")

    # each fragment main() that takes the derivatives: GPU_DERIVATIVES its
    # first statement, before meshCut() and any discard
    mains = 0
    for i, line in enumerate(lines):
        if '"\tvoid main() {\\n"' not in line.replace("    ", "\t"):
            continue
        body = []
        for later in lines[i + 1:i + 40]:
            if '"\t}\\n"' in later.replace("    ", "\t"):
                break
            body.append(later)
        if not any("GPU_DERIVATIVES" in b for b in body):
            continue
        mains += 1
        # its first statement, comments aside (a string of "// ...")
        for b in body:
            text = b.strip()
            content = re.sub(r'^"(\\t|\s)*', "", text)
            if not text or content.startswith("//"):
                continue
            if "GPU_DERIVATIVES" not in text:
                failures.append(f"line {i + 1}: main() has {text} before GPU_DERIVATIVES")
            break
    if mains == 0:
        failures.append("no fragment main() takes GPU_DERIVATIVES")

    print(f"shader-order: {len(inside)} lines of GPU_DERIVATIVES, {mains} main() taking it first; "
          f"{len(failures)} failures")
    for f in failures:
        print("FAILED: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
