// STT - Speech-to-Text using Sherpa-ONNX. Runs inside the gladys-asr process.

#include "stt.hpp"

#include <QDir>
#include <QFileInfo>
#include <cstring>

#include "../../modules/aimodmgr/catalog.hpp"
#include "../../modules/log/log.hpp"

static const int SAMPLE_RATE = 16000;
static const size_t MAX_SAMPLES = SAMPLE_RATE * 60 * 10;  // 10 min cap; Core auto-stops first
static const ma_uint64 CHUNK_FRAMES = SAMPLE_RATE * 60;   // file transcription: 1 min chunks

STT::STT() : m_is_context_ready(false), m_is_device_ready(false), m_recognizer(nullptr) {
  memset(&m_context, 0, sizeof(m_context));
  memset(&m_device, 0, sizeof(m_device));
}

STT::~STT() {
  qCInfo(lcStt) << "stopped";
  close_file();
  if (m_is_device_ready) {
    ma_device_uninit(&m_device);
  }
  if (m_is_context_ready) {
    ma_context_uninit(&m_context);
  }
  if (m_recognizer) {
    SherpaOnnxDestroyOfflineRecognizer(m_recognizer);
  }
}

// The catalog names the files of each model; the folder name selects the entry.
bool STT::init(const std::string& model_dir) {
  const QString dir = QString::fromStdString(model_dir);
  const auto it = ASR_CATALOG.find(QFileInfo(dir).fileName());
  if (it == ASR_CATALOG.end()) {
    qCCritical(lcStt) << "model not in the catalog:" << dir;
    return false;
  }
  const AsrFiles& files = it->second.files;
  const QDir root(dir);
  const std::string tokens = root.filePath(files.tokens).toStdString();
  const std::string encoder = root.filePath(files.encoder).toStdString();
  const std::string decoder = root.filePath(files.decoder).toStdString();
  const std::string joiner = root.filePath(files.joiner).toStdString();
  const std::string model_file = root.filePath(files.model).toStdString();

  SherpaOnnxOfflineRecognizerConfig config;
  memset(&config, 0, sizeof(config));
  config.model_config.tokens = tokens.c_str();
  config.model_config.num_threads = 1;
  config.model_config.provider = "cpu";
  config.decoding_method = "greedy_search";
  config.feat_config.sample_rate = SAMPLE_RATE;
  config.feat_config.feature_dim = 80;
  switch (files.engine) {
    case AsrEngine::Transducer:
      config.model_config.transducer.encoder = encoder.c_str();
      config.model_config.transducer.decoder = decoder.c_str();
      config.model_config.transducer.joiner = joiner.c_str();
      config.model_config.model_type = "nemo_transducer";
      break;
    case AsrEngine::SenseVoice:
      config.model_config.sense_voice.model = model_file.c_str();
      config.model_config.sense_voice.use_itn = 1;
      config.model_config.model_type = "sense_voice";
      break;
  }

  m_recognizer = SherpaOnnxCreateOfflineRecognizer(&config);
  if (!m_recognizer) {
    qCCritical(lcStt) << "failed to create recognizer from:" << dir;
    return false;
  }

  if (ma_context_init(NULL, 0, NULL, &m_context) != MA_SUCCESS) {
    qCCritical(lcStt) << "failed to initialize audio context";
    return false;
  }
  m_is_context_ready = true;
  return true;  // capture device is opened on the first start
}

// Selects the capture device by name ("default" = system default) and
// (re)initializes the device. Must not be called while the device is running.
bool STT::open_device(const QString& source) {
  if (m_is_device_ready) {
    ma_device_uninit(&m_device);
    m_is_device_ready = false;
  }

  m_config = ma_device_config_init(ma_device_type_capture);
  m_config.capture.format = ma_format_s16;
  m_config.capture.channels = 1;
  m_config.sampleRate = SAMPLE_RATE;
  m_config.dataCallback = data_callback;
  m_config.pUserData = this;
  m_config.capture.pDeviceID = NULL;

  if (source != QStringLiteral("default")) {
    ma_device_info* pInfos;
    ma_uint32 count;
    if (ma_context_get_devices(&m_context, NULL, NULL, &pInfos, &count) == MA_SUCCESS) {
      for (ma_uint32 i = 0; i < count; ++i) {
        if (QString::fromUtf8(pInfos[i].name) == source) {
          m_device_id = pInfos[i].id;
          m_config.capture.pDeviceID = &m_device_id;
          break;
        }
      }
    }
  }

  if (ma_device_init(&m_context, &m_config, &m_device) != MA_SUCCESS) {
    qCCritical(lcStt) << "failed to initialize capture device:" << source;
    return false;
  }
  m_is_device_ready = true;
  m_source = source;
  qCInfo(lcStt) << "capture device ready:" << source;
  return true;
}

// The device stays open between utterances; it is reopened only when the source changes.
bool STT::start_recording(const QString& source) {
  if (!m_recognizer || !m_is_context_ready) {
    return false;
  }
  if (m_is_device_ready && ma_device_is_started(&m_device)) {
    return true;
  }
  if (!m_is_device_ready || source != m_source) {
    if (!open_device(source)) {
      return false;
    }
  }

  m_buffer.clear();
  m_buffer.reserve(MAX_SAMPLES);
  m_dropped_frames = 0;
  if (ma_device_start(&m_device) != MA_SUCCESS) {
    qCCritical(lcStt) << "failed to start capture device";
    return false;
  }
  qCInfo(lcStt) << "audio recognition started";
  return true;
}

QString STT::stop_recording() {
  if (!m_is_device_ready || !ma_device_is_started(&m_device)) {
    return QString();
  }
  ma_device_stop(&m_device);  // joins the audio callback before we touch m_buffer
  qCInfo(lcStt) << "audio recognition stopped";
  if (m_dropped_frames > 0) {
    qCWarning(lcStt) << "buffer full, dropped frames:" << m_dropped_frames;
  }
  const QString text = transcribe(m_buffer.data(), m_buffer.size());
  m_buffer.clear();
  return text;
}

// Opens a file decoded to 16 kHz mono float. Its duration is counted by one full read, since
// Vorbis has no length. Refused while the microphone records.
std::optional<FileInfo> STT::open_file(const QString& path) {
  close_file();
  if (m_is_device_ready && ma_device_is_started(&m_device)) {
    qCWarning(lcStt) << "file refused while recording";
    return std::nullopt;
  }

  const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 1, SAMPLE_RATE);
#ifdef _WIN32
  const ma_result opened =
    ma_decoder_init_file_w(path.toStdWString().c_str(), &config, &m_file);
#else
  const ma_result opened = ma_decoder_init_file(path.toUtf8().constData(), &config, &m_file);
#endif
  if (opened != MA_SUCCESS) {
    qCCritical(lcStt) << "cannot decode file:" << path;
    return std::nullopt;
  }

  std::vector<float> scratch(SAMPLE_RATE);
  ma_uint64 frames = 0;
  for (;;) {
    ma_uint64 read = 0;
    const ma_result result =
      ma_decoder_read_pcm_frames(&m_file, scratch.data(), SAMPLE_RATE, &read);
    if (result != MA_SUCCESS && result != MA_AT_END) {
      qCCritical(lcStt) << "failed to read file:" << path;
      ma_decoder_uninit(&m_file);
      return std::nullopt;
    }
    frames += read;
    if (read == 0) {
      break;
    }
  }
  if (frames == 0) {
    qCCritical(lcStt) << "file has no audio:" << path;
    ma_decoder_uninit(&m_file);
    return std::nullopt;
  }

  m_is_file_open = true;
  m_file_chunks = static_cast<int>((frames + CHUNK_FRAMES - 1) / CHUNK_FRAMES);
  qCInfo(lcStt) << "file opened:" << path << m_file_chunks << "chunks";
  return FileInfo{static_cast<qint64>(frames * 1000 / SAMPLE_RATE), m_file_chunks};
}

// Seeks to chunk index, then transcribes up to 1 min of it. Silent chunks give "".
bool STT::read_file_chunk(int index, QString& text) {
  if (!m_is_file_open || index < 0 || index >= m_file_chunks) {
    return false;
  }
  if (ma_decoder_seek_to_pcm_frame(&m_file, static_cast<ma_uint64>(index) * CHUNK_FRAMES) !=
      MA_SUCCESS) {
    return false;
  }
  std::vector<float> samples(CHUNK_FRAMES);
  ma_uint64 read = 0;
  const ma_result result =
    ma_decoder_read_pcm_frames(&m_file, samples.data(), CHUNK_FRAMES, &read);
  if (result != MA_SUCCESS && result != MA_AT_END) {
    return false;
  }
  text = transcribe(samples.data(), static_cast<size_t>(read));
  return true;
}

void STT::close_file() {
  if (m_is_file_open) {
    ma_decoder_uninit(&m_file);
    m_is_file_open = false;
    m_file_chunks = 0;
  }
}

// Runs the recognizer on 16 kHz samples. "" when empty or silent.
QString STT::transcribe(const float* samples, size_t count) {
  if (count == 0) {
    return QString();
  }
  const SherpaOnnxOfflineStream* stream = SherpaOnnxCreateOfflineStream(m_recognizer);
  if (!stream) {
    qCCritical(lcStt) << "failed to create stream";
    return QString();
  }
  SherpaOnnxAcceptWaveformOffline(stream, SAMPLE_RATE, samples, static_cast<int32_t>(count));
  SherpaOnnxDecodeOfflineStream(m_recognizer, stream);
  const SherpaOnnxOfflineRecognizerResult* result = SherpaOnnxGetOfflineStreamResult(stream);
  QString text = result ? QString::fromUtf8(result->text).trimmed() : QString();
  if (!text.isEmpty()) {
    qCInfo(lcStt) << "transcription output:" << text;
  }
  SherpaOnnxDestroyOfflineRecognizerResult(result);
  SherpaOnnxDestroyOfflineStream(stream);
  return text;
}

void STT::data_callback(
  ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
  Q_UNUSED(pOutput);
  STT* self = static_cast<STT*>(pDevice->pUserData);

  const int16_t* pcm = static_cast<const int16_t*>(pInput);
  const size_t room = MAX_SAMPLES - self->m_buffer.size();
  const size_t kept = qMin(static_cast<size_t>(frameCount), room);
  for (size_t i = 0; i < kept; ++i) {
    self->m_buffer.push_back(static_cast<float>(pcm[i]) / 32768.0f);
  }
  self->m_dropped_frames += frameCount - kept;
}
