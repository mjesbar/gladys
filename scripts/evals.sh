~/gladys/dist/llama/llama-b9265/llama-server \
  --model ~/.cache/gladys/models/llm/Qwen3.5-0.8B-Q8_0.gguf \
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
  -r 'ASRInput' \
  -r 'FormatMode' \
  -r 'FormattedOutput' \
  -r 'Word Count' \
  --n-gpu-layers 99 \
  --mlock \
  --port 26001
  # --flash-attn on \
  # --min-p 0.05 \
  # --cache-type-k q8_0 \
