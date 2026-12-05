// STT - Speech-to-Text using Sherpa-ONNX. Runs inside the gladys-asr process.

#ifndef STT_H
#define STT_H

#include <QString>
#include <optional>
#include <string>
#include <vector>

#include "miniaudio/miniaudio.h"
#include "sherpa-onnx/c-api/c-api.h"

struct FileInfo {
  qint64 duration_ms;
  int chunks;  // 10 min chunks, the last one may be shorter
};

class STT {
 public:
  STT();
  ~STT();

  bool init(const std::string& model_dir);
  bool start_recording(const QString& source);  // "default" or a capture device name
  QString stop_recording();                     // decodes the utterance, "" when silent

  std::optional<FileInfo> open_file(const QString& path);  // one file at a time; nullopt on error
  bool read_file_chunk(int index, QString& text);          // decodes and transcribes chunk index
  void close_file();

 private:
  bool open_device(const QString& source);
  QString transcribe(const float* samples, size_t count);
  static void data_callback(
    ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);

  ma_context m_context;
  ma_device m_device;
  ma_device_config m_config;
  ma_device_id m_device_id;  // m_config.capture.pDeviceID points here
  bool m_is_context_ready;
  bool m_is_device_ready;
  QString m_source;  // device currently open

  const SherpaOnnxOfflineRecognizer* m_recognizer;
  std::vector<float> m_buffer;  // full utterance, decoded once on stop
  size_t m_dropped_frames = 0;  // frames lost when m_buffer hit MAX_SAMPLES

  ma_decoder m_file;
  bool m_is_file_open = false;
  int m_file_chunks = 0;
};

#endif  // STT_H
