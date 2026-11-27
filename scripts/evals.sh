~/gladys/dist/llama/llama-b9265/llama-server \
  --model ~/.cache/gladys/models/llm/Qwen3.5-0.8B-Q8_0.gguf \
  --ctx-size 2048 \
  --parallel 1 \
  --temperature 0.0 \
  --repeat-penalty 1.0 \
  --repeat-last-n 32 \
  --presence-penalty 0.2 \
  --reasoning off \
  --reasoning-budget 0 \
  --n-gpu-layers 99 \
  --mlock \
  --port 26001
  # --flash-attn on \
  # --min-p 0.05 \
  # --cache-type-k q8_0 \
