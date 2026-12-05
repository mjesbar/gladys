#!/usr/bin/env bash
# Prompts - Renders each eval prompt per FormatMode into src/apis/llm/prompts, keeping {{input}} open.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

python3 - "$ROOT" <<'PY'
import pathlib
import sys

from jinja2 import Environment, FileSystemLoader

root = pathlib.Path(sys.argv[1])
env = Environment(loader=FileSystemLoader(root), keep_trailing_newline=True)
out = root / "src/apis/llm/prompts"
out.mkdir(parents=True, exist_ok=True)

for wrapper in sorted((root / "evals/prompts").glob("*.md")):
    if wrapper.name == "prompt.md":
        continue
    for mode in ("Email", "Normal"):
        text = env.get_template(f"evals/prompts/{wrapper.name}").render(mode=mode, input="{{input}}")
        (out / f"{wrapper.stem}_{mode.lower()}.md").write_text(text, encoding="utf-8")
PY
