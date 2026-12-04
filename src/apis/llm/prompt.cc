// Prompt - Loads the proven eval prompt of the running model and fills it.

#include "prompt.hpp"

#include <QFile>
#include <QMap>

// Eval prompt name of each catalog LLM, by GGUF file name. Unknown models use the default.
static QString prompt_stem(const QString& model_file) {
  static const QMap<QString, QString> stems = {
    {"Qwen3.5-0.8B-Q8_0.gguf", "qwen3_5-0_8b"},
    {"qwen2.5-0.5b-instruct-q8_0.gguf", "qwen2_5-0_5b"},
    {"Llama-3.2-1B-Instruct-Q4_K_M.gguf", "llama3_2-1b"},
    {"granite-3.1-1b-a400m-instruct-Q5_K_M.gguf", "granite3_1-1b"},
    {"Falcon3-1B-Instruct-Q4_K_M.gguf", "falcon3-1b"},
  };
  return stems.value(model_file, "qwen3_5-0_8b");
}

// Prompt files are compiled in as Qt resources (src/apis/llm/prompts), one per model and mode.
static QString load_prompt(const QString& name) {
  QFile file(":/llm/prompts/" + name);
  if (!file.open(QIODevice::ReadOnly)) {
    return {};
  }
  return QString::fromUtf8(file.readAll());
}

QString build_prompt(const QString& model_file, const QString& text, const QString& style) {
  const QString mode = style == "Email" ? "email" : "normal";
  // The input is filled last, so dictated text is never scanned for placeholders.
  return load_prompt(prompt_stem(model_file) + "_" + mode + ".md").replace("{{input}}", text);
}
