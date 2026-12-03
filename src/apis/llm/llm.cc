// LLM - llama-server launch and completion request/reply for transcription formatting. Core spawns
// and supervises it.

#include "llm.hpp"

#include <QCoreApplication>
#include <QFileInfo>

#include "../../modules/aimodmgr/aimodmgr.hpp"
#include "../server.hpp"
#include "prompt.hpp"

#ifdef Q_OS_WIN
#define LLAMA_SERVER_BINARY "llama-server.exe"
#else
#define LLAMA_SERVER_BINARY "llama-server"
#endif

static QString llama_dir() { return QCoreApplication::applicationDirPath() + "/llama/llama-b9265"; }

QString llama_server_program() { return llama_dir() + "/" + LLAMA_SERVER_BINARY; }

QStringList llama_server_args() {
  return {"--model",
    selected_model_path(ModelKind::Llm),
    "--ctx-size",
    "2048",
    "--parallel",
    "1",
    "--temperature",
    "0.0",
    "--repeat-penalty",
    "1.05",
    "--repeat-last-n",
    "128",
    "--presence-penalty",
    "0.0",
    "--reasoning",
    "off",
    "--reasoning-budget",
    "0",
    "-r",
    "`",
    "-r",
    "\\n`",
    "-r",
    "```",
    "-r",
    "\\n```",
    "-r",
    "**",
    "-r",
    "\\n**",
    "-r",
    "[",
    "-r",
    "\\n[",
    "-r",
    "{",
    "-r",
    "\\n{",
    "-r",
    "NOTE:",
    "-r",
    "GOAL",
    "-r",
    "EXAMPLES",
    "-r",
    "RULES",
    "-r",
    "TASK",
    "-r",
    "ASRInput",
    "-r",
    "FormatMode",
    "-r",
    "FormattedOutput",
    "-r",
    "Word Count",
    "-r",
    "\\nThis format",
    "-r",
    "\\nThis output",
    "--n-gpu-layers",
    "99",
    "--mlock",
    "--port",
    QString::number(LLM_PORT)};
}

QProcessEnvironment llama_server_env() {
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("LD_LIBRARY_PATH", llama_dir() + ":" + env.value("LD_LIBRARY_PATH"));
  return env;
}

// Literal, deterministic replacements applied to the LLM output.
static QString apply_snippets(QString text, const QVariantMap& snippets) {
  for (auto it = snippets.cbegin(); it != snippets.cend(); ++it) {
    text.replace(it.key(), it.value().toString());
  }
  return text;
}

// Body for POST /completion: the model's proven eval prompt, raw, with its chat template.
QJsonObject build_format_request(const QString& text, const QVariantMap& settings) {
  const QString model_file = QFileInfo(selected_model_path(ModelKind::Llm)).fileName();

  QJsonObject json;
  json["prompt"] = build_prompt(model_file, text, settings.value("style").toString());
  json["n_predict"] = static_cast<int>(text.length() + 10);
  return json;
}

// An empty reply (request failed or malformed) yields the raw text, so the user never loses their
// dictation.
QString read_format_reply(
  const QJsonObject& reply, const QString& raw, const QVariantMap& snippets) {
  const QString result = apply_snippets(reply["content"].toString().trimmed(), snippets);
  return result.isEmpty() ? raw : result;
}
