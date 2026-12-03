#!/usr/bin/env bash
# Evals - Serves one LLM with llama-server, runs its promptfoo eval, stops the server on exit.
MODEL="${1:?usage: scripts/evals.sh <qwen3_5|qwen2_5|llama3_2|granite3_1|falcon3>}"
case "$MODEL" in
  qwen3_5) GGUF="Qwen3.5-0.8B-Q8_0.gguf"; PFPLABEL="llama:qwen3_5-0_8b" ;;
  qwen2_5) GGUF="qwen2.5-0.5b-instruct-q8_0.gguf"; PFPLABEL="llama:qwen2_5-0_5b" ;;
  llama3_2) GGUF="Llama-3.2-1B-Instruct-Q4_K_M.gguf"; PFPLABEL="llama:llama3_2-1b" ;;
  granite3_1) GGUF="granite-3.1-1b-a400m-instruct-Q5_K_M.gguf"; PFPLABEL="llama:granite3_1-1b" ;;
  falcon3) GGUF="Falcon3-1B-Instruct-Q4_K_M.gguf"; PFPLABEL="llama:falcon3-1b" ;;
  *) echo "unknown model: $MODEL" >&2; exit 1 ;;
esac

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

echo "START llama-server ..."
~/gladys/dist/llama/llama-b9265/llama-server \
  --model ~/.cache/gladys/models/llm/"$GGUF" \
  --ctx-size 2048 \
  --parallel 1 \
  --temperature 0.0 \
  --repeat-last-n  128 \
  --repeat-penalty 1.05 \
  --presence-penalty 0.0 \
  --reasoning off \
  --reasoning-budget 0 \
  -r '`' \
  -r '\n`' \
  -r '```' \
  -r '\n```' \
  -r '**' \
  -r '\n**' \
  -r '[' \
  -r '\n[' \
  -r '{' \
  -r '\n{' \
  -r 'NOTE' \
  -r 'GOAL' \
  -r 'EXAMPLES' \
  -r 'RULES' \
  -r 'TASK' \
  -r 'ASRInput' \
  -r 'FormatMode' \
  -r 'FormattedOutput' \
  -r 'Word Count' \
  -r '\nThis format' \
  -r '\nThis output' \
  --n-gpu-layers 99 \
  --mlock \
  --port 26001 >/dev/null 2>&1 &
  # --grammar-file ./evals/grammar.gbnf \

SERVER=$!
trap 'kill "$SERVER" 2>/dev/null; echo "TERMINATE llama-server OK"' EXIT INT TERM

for _ in $(seq 120); do
  curl -sf http://localhost:26001/health >/dev/null && break
  sleep 1
done

echo "START llama-server READY!"

echo "START promptfoo eval ..."
mkdir -p "evals/results"

promptfoo eval \
  --no-cache \
  -j 6 \
  -c "$ROOT/evals/promptfooconfig.yaml" \
  --filter-providers $PFPLABEL \
  --output "$ROOT/evals/results/$PFPLABEL.json"

echo "TERMINATE promptfoo eval OK"

sleep 2
