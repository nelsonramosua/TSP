#!/usr/bin/env python3
"""Draws the diagrams of docs/ARCHITECTURE.md into the images that the README shows.

Usage: python3 tools/make_diagrams.py      (or `make diagrams`)

Needs playwright (`pip install playwright && playwright install chromium`), and the network, for the same mermaid as the site.
"""
import os
import re

from playwright.sync_api import sync_playwright

DOCS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs")
IMAGES = {"System Overview": "systemOverview.png", "Data Flow": "dataFlowDiagram.png", "Module Dependencies": "moduleDependencies.png"}
PAGE = """<body style="margin:0;background:white"><div id="out" style="display:inline-block;padding:12px"></div><script type="module">
import mermaid from "https://cdn.jsdelivr.net/npm/mermaid@10/dist/mermaid.esm.min.mjs";
mermaid.initialize({ startOnLoad: false, flowchart: { useMaxWidth: false }, sequence: { useMaxWidth: false } });
window.draw = async (source) => { document.getElementById("out").innerHTML = (await mermaid.render("diagram", source)).svg; };
</script>"""


def main():
    with open(os.path.join(DOCS, "ARCHITECTURE.md"), encoding="utf-8") as f:
        diagrams = dict(re.findall(r"^## ([^\n]+)\n```mermaid\n(.*?)^```", f.read(), re.M | re.S))
    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path=os.environ.get("CHROMIUM"))
        page = browser.new_page(viewport={"width": 4000, "height": 3000}, device_scale_factor=1.5)
        page.set_content(PAGE)
        page.wait_for_function("() => !!window.draw")
        for title, image in IMAGES.items():
            page.evaluate("(source) => draw(source)", diagrams[title])
            page.locator("#out").screenshot(path=os.path.join(DOCS, image))
            print(image)
        browser.close()


if __name__ == "__main__":
    main()
