#!/usr/bin/env python3
"""Render SVG diagram sources in doc/src/ to 2x PNG via rsvg-convert.

SVGs store clean relative <image href="..."> paths (e.g. ../../../../images/automotive/realistic/...).
Because librsvg blocks parent-directory (..) file URIs by default, this helper resolves relative
image hrefs to in-memory data URIs before piping the SVG to rsvg-convert -z 2.

Usage:
    python3 doc/src/tools/render_svg_figures.py                  # render all SVGs in users-guide & developers-guide
    python3 doc/src/tools/render_svg_figures.py path/to/a.svg    # render specific SVG file(s)
"""

import base64
import glob
import os
import re
import subprocess
import sys

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
DEFAULT_DIRS = [
    os.path.join(REPO_ROOT, "doc", "src", "users-guide", "figures"),
    os.path.join(REPO_ROOT, "doc", "src", "developers-guide", "figures"),
]
HREF_RE = re.compile(r'(\bhref=")([^"]+\.png)(")')


def inline_relative_images(svg_text, svg_dir):
    def repl(match):
        prefix, rel_path, suffix = match.groups()
        if rel_path.startswith(("data:", "http://", "https://")):
            return match.group(0)
        abs_path = os.path.normpath(os.path.join(svg_dir, rel_path))
        if not os.path.isfile(abs_path):
            raise FileNotFoundError(f"Referenced icon not found: {rel_path} (resolved to {abs_path})")
        with open(abs_path, "rb") as f:
            b64 = base64.b64encode(f.read()).decode("ascii")
        return f"{prefix}data:image/png;base64,{b64}{suffix}"

    return HREF_RE.sub(repl, svg_text)


def render_svg(svg_path, scale=2):
    svg_path = os.path.abspath(svg_path)
    out_path = os.path.splitext(svg_path)[0] + ".png"
    with open(svg_path, "r", encoding="utf-8") as f:
        svg_text = f.read()
    inlined = inline_relative_images(svg_text, os.path.dirname(svg_path))
    subprocess.run(
        ["rsvg-convert", "-z", str(scale), "-o", out_path, "-"],
        input=inlined.encode("utf-8"),
        check=True,
    )
    print(f"Rendered {os.path.relpath(svg_path, REPO_ROOT)} -> {os.path.relpath(out_path, REPO_ROOT)}")


def main():
    targets = sys.argv[1:]
    if not targets:
        for d in DEFAULT_DIRS:
            targets.extend(sorted(glob.glob(os.path.join(d, "*.svg"))))
    if not targets:
        print("No SVG files found.", file=sys.stderr)
        sys.exit(1)
    for svg_path in targets:
        render_svg(svg_path)


if __name__ == "__main__":
    main()
