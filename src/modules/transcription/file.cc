// File Transcription - Transcribes an audio file in 30 s chunks: ASR, then LLM per chunk, joined
// into <name>-gladys-transcription.txt. Exposed to the File Transcription window.

#include "file.hpp"

#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QUrl>

#include "../../apis/llm/llm.hpp"
#include "../../apis/server.hpp"
#include "../log/log.hpp"

static const int MAX_ATTEMPTS = 3;                  // per chunk, for ASR and for LLM
static const int FILE_TIMEOUT_MS = 10 * 60 * 1000;  // one chunk on CPU, ASR or LLM
static const char* AUDIO_FILTER = "Audio (*.wav *.flac *.mp3)";

static QString api_url(quint16 port, const char* path) {
  return QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(path);
}

FileTranscriber::FileTranscriber(QObject* parent) : QObject(parent) {}

QVariantMap FileTranscriber::state() const {
  return {
    {"name", QFileInfo(m_path).fileName()},
    {"size", m_size},
    {"durationMs", m_duration_ms},
    {"chunks", m_chunks},
    {"done", m_done},
    {"busy", m_busy},
    {"error", m_error},
    {"output", m_output},
  };
}

// Picks an audio file and asks gladys-asr to open it. Any previously opened file is replaced.
void FileTranscriber::pick() {
  if (m_busy) {
    return;
  }
  const QString path =
    QFileDialog::getOpenFileName(nullptr, tr("Select audio file"), QString(), AUDIO_FILTER);
  if (!path.isEmpty()) {
    open(path);
  }
}

void FileTranscriber::open(const QString& path) {
  m_busy = true;
  m_error.clear();
  m_output.clear();
  m_path.clear();
  emit transcriptReset();
  emit stateChanged();
  const QJsonObject body{{"action", "file_open"}, {"path", path}};
  post(api_url(ASR_PORT, "/file"), body, [this, path](const QJsonObject& reply) {
    m_busy = false;
    if (!reply.contains("chunks")) {
      m_error = tr("Unsupported or unreadable file");
    } else {
      m_path = path;
      m_size = QFileInfo(path).size();
      m_duration_ms = reply.value("duration_ms").toInteger();
      m_chunks = reply.value("chunks").toInt();
      m_done = 0;
      m_parts.clear();
    }
    emit stateChanged();
  });
}

// Chunks run strictly in order: one ASR call, then one LLM call, then the next chunk.
void FileTranscriber::start() {
  if (m_busy || m_path.isEmpty()) {
    return;
  }
  m_busy = true;
  m_error.clear();
  m_output.clear();
  m_done = 0;
  m_parts.clear();
  emit transcriptReset();
  emit stateChanged();
  run_chunk(0, 1);
}

void FileTranscriber::run_chunk(int chunk, int attempt) {
  const QJsonObject body{{"action", "file_chunk"}, {"index", chunk}};
  post(api_url(ASR_PORT, "/file"), body, [this, chunk, attempt](const QJsonObject& reply) {
    if (reply.contains("text")) {
      run_format(chunk, reply.value("text").toString(), 1);
    } else if (attempt < MAX_ATTEMPTS) {
      run_chunk(chunk, attempt + 1);
    } else {
      fail(tr("Chunk %1 failed in speech recognition").arg(chunk + 1));
    }
  });
}

// The LLM always formats in Normal style. An empty reply is retried; after the last attempt the
// raw text of the chunk is kept.
void FileTranscriber::run_format(int chunk, const QString& text, int attempt) {
  post(api_url(LLM_PORT, "/completion"),
    build_format_request(text, {{"style", "Normal"}}),
    [this, chunk, text, attempt](const QJsonObject& reply) {
      const bool empty = reply.value("content").toString().trimmed().isEmpty();
      if (empty && attempt < MAX_ATTEMPTS) {
        run_format(chunk, text, attempt + 1);
        return;
      }
      store(chunk, read_format_reply(reply, text, {}));
    });
}

void FileTranscriber::store(int chunk, const QString& text) {
  m_done = chunk + 1;
  if (!text.isEmpty()) {  // silent chunks add no line
    m_parts << text;
    emit chunkDone(text);
  }
  emit stateChanged();
  if (m_done < m_chunks) {
    run_chunk(m_done, 1);
  } else {
    write_output();
  }
}

// QSaveFile writes a temp file and renames it over the old output, so a failed write never leaves a
// half file.
void FileTranscriber::write_output() {
  const QFileInfo source(m_path);
  const QString output =
    source.absolutePath() + "/" + source.completeBaseName() + "-gladys-transcription.txt";
  QSaveFile file(output);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text) ||
      file.write(m_parts.join("\n").toUtf8()) < 0 || !file.commit()) {
    fail(tr("Cannot write %1").arg(output));
    return;
  }
  m_output = output;
  m_busy = false;
  qCInfo(lcMain) << "file transcription written:" << output;
  emit stateChanged();
}

void FileTranscriber::fail(const QString& reason) {
  qCCritical(lcMain) << "file transcription failed:" << reason;
  m_busy = false;
  m_error = reason;
  emit stateChanged();
}

// Empty object on any network or HTTP error, so each caller decides whether to retry.
void FileTranscriber::post(
  const QString& url, const QJsonObject& body, std::function<void(const QJsonObject&)> done) {
  QNetworkRequest request{QUrl(url)};
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  request.setTransferTimeout(FILE_TIMEOUT_MS);
  QNetworkReply* reply =
    m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(reply, &QNetworkReply::finished, this, [reply, done]() {
    reply->deleteLater();
    done(reply->error() == QNetworkReply::NoError
        ? QJsonDocument::fromJson(reply->readAll()).object()
        : QJsonObject());
  });
}
