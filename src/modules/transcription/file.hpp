// File Transcription - Transcribes an audio file in 30 s chunks: ASR, then LLM per chunk, joined
// into <name>-gladys-transcription.txt. Exposed to the File Transcription window.

#ifndef TRANSCRIPTION_FILE_HPP
#define TRANSCRIPTION_FILE_HPP

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <functional>

class FileTranscriber : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)

 public:
  explicit FileTranscriber(QObject* parent = nullptr);

  Q_INVOKABLE void pick();   // native file dialog, then opens the chosen file in gladys-asr
  Q_INVOKABLE void start();  // transcribes the open file and writes the output next to it

  QVariantMap state() const;  // name, size, durationMs, chunks, done, busy, error, output
  bool busy() const { return m_busy; }  // dictation is locked while a file is in flight

 signals:
  void stateChanged();
  void transcriptReset();                    // a job or a new file starts: clear the transcript
  void chunkDone(const QString& text);  // one formatted chunk, in order

 private:
  void open(const QString& path);
  void run_chunk(int chunk, int attempt);
  void run_format(int chunk, const QString& text, int attempt);
  void store(int chunk, const QString& text);
  void write_output();
  void fail(const QString& reason);
  void post(
    const QString& url, const QJsonObject& body, std::function<void(const QJsonObject&)> done);

  QNetworkAccessManager m_network;
  QString m_path;
  QString m_output;
  QString m_error;
  qint64 m_size = 0;
  qint64 m_duration_ms = 0;
  int m_chunks = 0;
  int m_done = 0;
  QStringList m_parts;  // formatted chunks, in order
  bool m_busy = false;  // an open or a job is in flight
};

#endif  // TRANSCRIPTION_FILE_HPP
