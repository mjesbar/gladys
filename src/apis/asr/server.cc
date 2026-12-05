// gladys-asr - Speech-to-text API: GET /alive, POST /transcribe and /file on 127.0.0.1:26000.
// Usage: gladys-asr <model_dir>. Exits when its stdin closes.

#include <QCoreApplication>
#include <QHttpServer>
#include <QTcpServer>

#include <optional>

#include "../../modules/log/log.hpp"
#include "../server.hpp"
#include "stt.hpp"

// {"action":"start","inputSource":"..."} starts capture; {"action":"stop"} returns {"text":"..."}.
static QHttpServerResponse transcribe(STT& stt, const QHttpServerRequest& request) {
  const QJsonObject body = parse_body(request);
  const QString action = body.value("action").toString();
  if (action == "start") {
    if (!stt.start_recording(body.value("inputSource").toString(QStringLiteral("default")))) {
      return error_reply(QHttpServerResponder::StatusCode::ServiceUnavailable, "capture unavailable");
    }
    return QJsonObject{{"status", "recording"}};
  }
  if (action == "stop") {
    return QJsonObject{{"text", stt.stop_recording()}};
  }
  return error_reply(QHttpServerResponder::StatusCode::BadRequest, "action must be start or stop");
}

// {"action":"file_open","path":"..."} returns {"duration_ms","chunks"}; {"action":"file_chunk",
// "index":i} returns {"text"}; {"action":"file_close"} closes the file.
static QHttpServerResponse file(STT& stt, const QHttpServerRequest& request) {
  const QJsonObject body = parse_body(request);
  const QString action = body.value("action").toString();
  if (action == "file_open") {
    const std::optional<FileInfo> info = stt.open_file(body.value("path").toString());
    if (!info) {
      return error_reply(QHttpServerResponder::StatusCode::BadRequest, "cannot open file");
    }
    return QJsonObject{{"duration_ms", info->duration_ms}, {"chunks", info->chunks}};
  }
  if (action == "file_chunk") {
    QString text;
    if (!stt.read_file_chunk(body.value("index").toInt(-1), text)) {
      return error_reply(QHttpServerResponder::StatusCode::ServiceUnavailable, "chunk unavailable");
    }
    return QJsonObject{{"text", text}};
  }
  if (action == "file_close") {
    stt.close_file();
    return QJsonObject{{"status", "closed"}};
  }
  return error_reply(QHttpServerResponder::StatusCode::BadRequest,
    "action must be file_open, file_chunk or file_close");
}

int main(int argc, char* argv[]) {
  log_setup();
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    qCCritical(lcStt) << "usage: gladys-asr <model_dir>";
    return 1;
  }

  STT stt;
  if (!stt.init(argv[1])) {
    return 1;
  }

  QHttpServer server;
  server.route("/alive", QHttpServerRequest::Method::Get,
               []() { return QHttpServerResponse(QJsonObject{{"status", "ok"}}); });
  server.route("/transcribe", QHttpServerRequest::Method::Post,
               [&stt](const QHttpServerRequest& request) { return transcribe(stt, request); });
  server.route("/file", QHttpServerRequest::Method::Post,
               [&stt](const QHttpServerRequest& request) { return file(stt, request); });

  QTcpServer tcp;
  if (!serve_local(server, tcp, ASR_PORT)) {
    qCCritical(lcStt) << "failed to listen on port" << ASR_PORT;
    return 1;
  }
  qCInfo(lcStt) << "listening on 127.0.0.1:" << ASR_PORT;

  quit_when_stdin_closes();
  return app.exec();
}
