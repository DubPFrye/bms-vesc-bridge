"""Build the FryePower guide page from docs/guide.md.

Usage:
    python tools/build_page.py [-o OUT_DIR] [--site-styles PATH]

Writes OUT_DIR (default: site/bms-translator) containing:
    index.html              the guide, wrapped in the FryePower site header/footer
    wiring.svg              from hardware/
    images/                 from docs/images/
    downloads/*.zip         source zip of the tracked firmware + licenses

The page links ../styles.css (the website's shared stylesheet). Pass --site-styles to
copy a styles.css next to OUT_DIR for a standalone local preview.

Licensed GPL-3.0 (this script); the generated page content is CC BY-SA 4.0.
"""
from __future__ import annotations

import argparse
import datetime as dt
import html
import re
import shutil
import subprocess
import zipfile
from pathlib import Path

import markdown

ROOT = Path(__file__).resolve().parent.parent
REPO_URL = "https://github.com/DubPFrye/LLT-VESC-Bridge"

LOGO_SVG = (
    '<svg viewBox="49 48 1065 355" aria-hidden="true"><path fill="currentColor" fill-rule="evenodd" '
    'd="M86,340 L151,340 L208,241 L304,241 L334,187 L236,187 L285,103 L584,103 L597,136 L567,187 '
    'L473,187 L506,125 L443,125 L320,340 L383,340 L440,241 L491,241 L532,340 L598,340 L558,241 '
    'L600,241 L659,140 L623,49 L253,49 Z M874,49 L810,49 L749,155 L705,49 L645,49 L714,217 '
    'L631,360 L73,360 L50,402 L672,402 Z M1113,49 L898,49 L706,381 L696,402 L911,402 L942,346 '
    'L793,346 L820,295 L852,241 L955,241 L986,187 L883,187 L932,103 L1083,103 Z"/></svg>'
)

PAGE_CSS = """
  .guide { padding: 48px 0 80px; }
  .guide .wrap { max-width: 860px; }
  .guide h2 { margin: 48px 0 12px; padding-top: 8px; border-top: 1px solid var(--line); }
  .guide h2:first-child { margin-top: 0; border-top: 0; }
  .guide h3 { margin: 28px 0 8px; }
  .guide p, .guide li { max-width: 72ch; }
  .guide img { display: block; max-width: 100%; height: auto; border-radius: var(--radius); border: 1px solid var(--line); margin: 18px 0 8px; }
  .guide p > em:only-child { color: var(--muted); font-size: .92rem; }
  .guide code { font-family: ui-monospace, SFMono-Regular, Consolas, monospace; font-size: .9em; background: var(--surface); border: 1px solid var(--line); border-radius: 5px; padding: 1px 5px; }
  .guide pre { background: var(--surface); border: 1px solid var(--line); border-radius: 10px; padding: 14px; overflow-x: auto; }
  .guide pre code { border: 0; padding: 0; }
  .guide table { width: 100%; border-collapse: collapse; margin: 14px 0 20px; font-size: .95rem; }
  .guide th, .guide td { text-align: left; padding: 9px 12px; border-bottom: 1px solid var(--line); vertical-align: top; }
  .guide th { background: var(--surface); }
  .guide blockquote { margin: 20px 0; padding: 14px 18px; border-radius: 10px; background: color-mix(in srgb, #d99a1e 14%, var(--surface)); border: 1px solid color-mix(in srgb, #d99a1e 45%, transparent); }
  .guide blockquote p { margin: 0; }
  .guide a { color: var(--accent); }
  .toc { background: var(--surface); border: 1px solid var(--line); border-radius: var(--radius); padding: 18px 22px; margin: 0 0 40px; }
  .toc strong { display: block; margin-bottom: 6px; }
  .toc ol { margin: 0; padding-left: 1.3em; columns: 2; column-gap: 32px; }
  @media (max-width: 640px) { .toc ol { columns: 1; } }
  .meta { color: var(--muted); font-size: .88rem; margin-top: 48px; }
"""


def parse_front_matter(text: str) -> tuple[dict[str, str], str]:
    meta: dict[str, str] = {}
    if text.startswith("---"):
        _, block, body = text.split("---", 2)
        for line in block.strip().splitlines():
            key, _, value = line.partition(":")
            meta[key.strip()] = value.strip()
        return meta, body
    return meta, text


def git(*args: str) -> str:
    try:
        return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        return ""


def build_source_zip(dest: Path) -> None:
    """Zip the git-tracked firmware plus licenses/readme (falls back to the working tree)."""
    files = git("ls-files", "firmware", "LICENSE", "README.md", "hardware").splitlines()
    if not files:
        files = [str(p.relative_to(ROOT)) for p in (ROOT / "firmware").rglob("*")
                 if p.is_file() and "Debug" not in p.parts and "Release" not in p.parts]
        files += ["LICENSE", "README.md"]
    dest.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(dest, "w", zipfile.ZIP_DEFLATED) as zf:
        for f in files:
            src = ROOT / f
            if src.is_file():
                zf.write(src, f"LLT-VESC-Bridge/{f}")


def render(meta: dict[str, str], body_md: str) -> str:
    md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "attr_list", "sane_lists"],
                           extension_configs={"toc": {"toc_depth": "2"}})
    body_html = md.convert(body_md)
    toc_items = "".join(
        f'<li><a href="#{t["id"]}">{html.escape(t["name"])}</a></li>' for t in md.toc_tokens
    )
    title = meta.get("title", "Guide")
    summary = meta.get("summary", "")
    status = meta.get("status", "")
    sha = git("rev-parse", "--short", "HEAD") or "local"
    built = dt.date.today().isoformat()
    badge = f'<span class="badge">{html.escape(status)}</span>' if status else ""

    return f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)} | FryePower</title>
<meta name="description" content="{html.escape(summary)}">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Michroma&display=swap">
<link rel="stylesheet" href="../styles.css">
<style>{PAGE_CSS}</style>
</head>
<body>

<header class="nav">
  <div class="wrap">
    <a class="brand" href="../" aria-label="FryePower home">
      {LOGO_SVG}
      <span class="power" aria-hidden="true">POWER</span>
    </a>
    <nav aria-label="Main">
      <ul>
        <li><a href="../#projects">Projects</a></li>
        <li class="hide-sm"><a href="../#parts">Parts</a></li>
        <li><a class="nav-cta" href="../configurator/">Configure<span class="hide-sm"> a pack</span></a></li>
      </ul>
    </nav>
  </div>
</header>

<main>
  <section class="hero compact">
    <div class="wrap">
      <div class="eyebrow">Project guide</div>
      <h1>{html.escape(title)}</h1>
      <p>{html.escape(summary)}</p>
      <div style="margin-top:18px">{badge}</div>
    </div>
  </section>

  <section class="guide">
    <div class="wrap">
      <nav class="toc" aria-label="Contents"><strong>Contents</strong><ol>{toc_items}</ol></nav>
      {body_html}
      <p class="meta">Built {built} from <a href="{REPO_URL}/commit/{sha}">{sha}</a> ·
        <a href="{REPO_URL}">Source on GitHub</a></p>
    </div>
  </section>
</main>

<footer>
  <div class="wrap">&copy; <span id="yr">2026</span> FryePower. Guide content CC BY-SA 4.0; firmware GPL-3.0.</div>
</footer>
<script>document.getElementById('yr').textContent = new Date().getFullYear();</script>
</body>
</html>
"""


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-o", "--out", type=Path, default=ROOT / "site" / "bms-translator")
    ap.add_argument("--site-styles", type=Path, help="copy this styles.css to OUT_DIR/../ for local preview")
    args = ap.parse_args()

    out: Path = args.out.resolve()
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    meta, body = parse_front_matter((ROOT / "docs" / "guide.md").read_text(encoding="utf-8"))
    # Images live under docs/images; the page serves them from images/.
    body = re.sub(r"\]\(images/", "](images/", body)
    (out / "index.html").write_text(render(meta, body), encoding="utf-8")

    shutil.copy2(ROOT / "hardware" / "wiring.svg", out / "wiring.svg")
    if (ROOT / "docs" / "images").is_dir():
        shutil.copytree(ROOT / "docs" / "images", out / "images")
    build_source_zip(out / "downloads" / "LLT-VESC-Bridge-source.zip")

    if args.site_styles:
        shutil.copy2(args.site_styles, out.parent / "styles.css")

    print(f"Built {out}")


if __name__ == "__main__":
    main()
