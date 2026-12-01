// Prompt - Loads the proven eval prompt of the running model and fills it.

#ifndef LLM_PROMPT_H
#define LLM_PROMPT_H

#include <QString>

// Prompt of the GGUF file, with {{mode}} and {{input}} filled. style: Email, or any other mode.
QString build_prompt(const QString& model_file, const QString& text, const QString& style);

#endif  // LLM_PROMPT_H
