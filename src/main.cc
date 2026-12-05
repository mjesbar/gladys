// Gladys - Entry point. Starts the module threads, the core and the UI. Owns shutdown.

#include <QApplication>
#include <QEventLoop>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QScreen>
#include <QSocketNotifier>
#include <QThread>
#include <QWindow>
#include <vector>

#include "core.hpp"
#include "modules/aimodmgr/aimodmgr.hpp"
#include "modules/audio/levels.hpp"
#include "modules/audio/sfx.hpp"
#include "modules/data/data.hpp"
#include "modules/keypaste/paste.hpp"
#include "modules/keytoggle/toggle.hpp"
#include "modules/log/log.hpp"
#include "modules/settings/setting.hpp"
#include "modules/transcription/file.hpp"
#include "modules/ui/history.hpp"
#include "modules/ui/osshadow.hpp"
#include "modules/ui/onboarding.hpp"
#include "modules/ui/overlay.hpp"
#include "modules/ui/settings.hpp"
#include "modules/ui/tray.hpp"
#include "modules/ui/waves.hpp"
#ifdef __APPLE__
#include "modules/ui/macos.hpp"
#endif

#ifndef _WIN32
#include <unistd.h>

#include <csignal>

static int g_signal_pipe[2];

// Async-signal-safe: only writes a byte; the Qt loop does the real shutdown.
static void on_signal(int) {
  char c = 0;
  (void)!write(g_signal_pipe[1], &c, 1);
}
#endif

#ifdef _WIN32
#include <windows.h>

#include <cstdio>
#include <string>

// Adds <exe dir>/lib to the DLL search path. Must run before any Qt call.
static bool set_dll_directory() {
  wchar_t path[MAX_PATH];
  if (GetModuleFileNameW(nullptr, path, MAX_PATH) == 0) return false;
  std::wstring dir(path);
  dir.resize(dir.find_last_of(L'\\'));
  return SetDllDirectoryW((dir + L"\\lib").c_str()) != FALSE;
}

// Logs go to the parent terminal when started from one; double-click has none.
static void attach_parent_console() {
  if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
  FILE* f = nullptr;
  freopen_s(&f, "CONOUT$", "w", stdout);
  freopen_s(&f, "CONOUT$", "w", stderr);
  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  if (GetConsoleMode(out, &mode)) {
    SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
  }
}
#endif

// Loads the embedded fonts (src/assets).
static void load_fonts() {
  QFontDatabase::addApplicationFont(":/fonts/RobotoSlab-Regular.ttf");
  QFontDatabase::addApplicationFont(":/fonts/RobotoSlab-Bold.ttf");
  QFontDatabase::addApplicationFont(":/fonts/Molle-Regular.ttf");
}

// The connected screen with this name, or the primary screen when it is not connected.
static QScreen* screen_named(const QString& name) {
  for (QScreen* screen : QGuiApplication::screens()) {
    if (screen->name() == name) {
      return screen;
    }
  }
  return QGuiApplication::primaryScreen();
}

// Fades a splash or setup window out, then deletes it.
static void fade_out(QObject* window) {
  QEventLoop fading;
  QObject::connect(window, SIGNAL(fadeOutFinished()), &fading, SLOT(quit()));
  QMetaObject::invokeMethod(window, "fadeOut");
  fading.exec();
  window->deleteLater();
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
  if (!set_dll_directory()) return 1;
  attach_parent_console();
#endif
#ifdef __linux__
  qputenv("QT_QPA_PLATFORM", "xcb");
#endif

  log_setup();

  QApplication app(argc, argv);
  app.setApplicationName("Gladys");
  app.setWindowIcon(QIcon(":/icons/icon.svg"));
  app.setQuitOnLastWindowClosed(false);
  load_fonts();
  QFont ui_font("Roboto Slab");
  ui_font.setPixelSize(13);
  app.setFont(ui_font);
  qCInfo(lcMain) << "started";

  // Each module runs on its own thread. Settings owns the in-memory preferences and the device
  // list.
  Setting* setting = new Setting();
  QThread* settings_thread = new QThread(&app);
  setting->moveToThread(settings_thread);

  // The hotkey hook is installed on its own thread by Toggle::start.
  Toggle* toggle = new Toggle();
  QThread* toggle_thread = new QThread(&app);
  toggle->moveToThread(toggle_thread);
  QObject::connect(toggle_thread, &QThread::started, toggle, &Toggle::start);
  QObject::connect(toggle, &Toggle::STARTED, &app, [&app](bool ok) {
    if (!ok) {
      qCCritical(lcMain) << "hotkey unavailable";
      app.exit(1);
    }
  });

  // Keystrokes run on their own thread; the clipboard stays on the GUI thread.
  Paste* paste = new Paste();
  paste->init();
  QThread* paste_thread = new QThread(&app);
  paste->moveToThread(paste_thread);

  // Data is the only module that touches SQLite. It owns its thread and its single connection.
  Data* data = Data::create();
  QThread* data_thread = new QThread(&app);
  data->moveToThread(data_thread);

  for (QThread* t : {settings_thread, toggle_thread, paste_thread, data_thread}) {
    t->start();
  }
  // Stops the module threads on every return path, including startup failures.
  // Data closes after the queued writes, which sit ahead of the close call in its queue.
  struct ThreadStopper {
    std::vector<QThread*> threads;
    Toggle* toggle;
    Data* data;
    ~ThreadStopper() {
      qCInfo(lcMain) << "quitting";
#ifdef __APPLE__
      toggle->stop();  // the macOS hotkey loop runs inside start(), so quit() cannot end it
#endif
      QMetaObject::invokeMethod(data, "close", Qt::BlockingQueuedConnection);
      for (QThread* t : threads) {
        t->quit();
        t->wait();
      }
      delete data;
    }
  } stop_threads{{settings_thread, toggle_thread, paste_thread, data_thread}, toggle, data};

  // Settings bridge calls the settings thread, so it starts after the thread.
  Waves waves;
  AudioLevels levels;  // wave bars read the mic directly, not the ASR process
  if (!levels.init()) {
    return 1;
  }
  Sfx sfx;
  sfx.init();
  SettingsBridge settings_bridge(setting);
  HistoryBridge history_bridge;
  ModelsBridge models_bridge;
  OverlayBridge overlay_bridge;
  OnboardingBridge onboarding_bridge(data);
  FileTranscriber file_transcriber;
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("waves", &waves);
  engine.rootContext()->setContextProperty("sfx", &sfx);
  engine.rootContext()->setContextProperty("settingsBridge", &settings_bridge);
  engine.rootContext()->setContextProperty("historyBridge", &history_bridge);
  engine.rootContext()->setContextProperty("modelsBridge", &models_bridge);
  engine.rootContext()->setContextProperty("overlayBridge", &overlay_bridge);
  engine.rootContext()->setContextProperty("onboardingBridge", &onboarding_bridge);
  engine.rootContext()->setContextProperty("fileTranscriber", &file_transcriber);

  // Storage opens before settings load. A failure raises the popup; the app keeps running on
  // defaults. The popup is loaded before the splash, so rootObjects().last() is the splash after
  // load.
  QObject::connect(data, &Data::STORAGE_FAILED, &app, [&engine](const QString& what) {
    engine.loadFromModule("Gladys", "StorageError");
    QMetaObject::invokeMethod(engine.rootObjects().last(), "show_error", Q_ARG(QString, what));
  });
  QMetaObject::invokeMethod(data, "open", Qt::BlockingQueuedConnection);
  QMetaObject::invokeMethod(setting, "load", Qt::BlockingQueuedConnection);

  // First run with a missing default model: Setup replaces the first Splash, then Splash shows
  // again.
  if (needs_setup()) {
    engine.loadFromModule("Gladys", "Setup");
    QObject* setup = engine.rootObjects().last();
    QEventLoop downloading;
    QObject::connect(setup, SIGNAL(finished()), &downloading, SLOT(quit()));
    QObject::connect(setup, SIGNAL(aborted()), &downloading, SLOT(quit()));
    downloading.exec();
    if (!setup->property("confirmed").toBool()) {  // quit or closed before the models were ready
      return 1;
    }
    setup->deleteLater();
  }

  engine.loadFromModule("Gladys", "Splash");
  if (engine.rootObjects().isEmpty()) {
    qCCritical(lcMain) << "failed to load splash";
    return 1;
  }
  QObject* splash = engine.rootObjects().last();
  // Fade-in ends before Core can finish, so a fast READY never cuts the splash short.
  QEventLoop showing;
  QObject::connect(splash, SIGNAL(fadeInFinished()), &showing, SLOT(quit()));
  showing.exec();

  // gladys-asr and gladys-llm are separate processes owned by the core. Models come from the
  // settings, so this follows open.
  const QString model_dir = selected_model_path(ModelKind::Asr);
  Core core(model_dir, paste);
  QObject::connect(&models_bridge, &ModelsBridge::selected, &core, [&core](int kind) {
    core.reload(static_cast<ModelKind>(kind));
  });
  QObject::connect(&core, &Core::LOADING_CHANGED, &models_bridge, &ModelsBridge::set_loading);
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, &core, &Core::update_config);
  // The lambda's context is data, so it runs on the Data thread.
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, data, [data](const QVariantMap& s) {
    data->set_toggles(s.value("storeTranscriptions").toBool(), s.value("storeLogs").toBool());
  });
  // Dictation is locked while a file job uses gladys-asr.
  QObject::connect(toggle, &Toggle::KEY_PRESSED, &core, [&core, &file_transcriber]() {
    if (!file_transcriber.busy()) {
      core.hotkey_down();
    }
  });
  QObject::connect(toggle, &Toggle::KEY_RELEASED, &core, &Core::hotkey_up);
  // Runs on the GUI thread: the macOS hotkey loop does not process queued Qt events.
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, &app, [toggle](const QVariantMap& s) {
    toggle->set_profile(s.value("hotkeyProfile").toString());
  });
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, &levels, [&levels](const QVariantMap& s) {
    levels.set_source(s.value("inputSource").toString());
  });
  QObject::connect(&levels, &AudioLevels::LEVELS_UPDATED, &waves, &Waves::update_levels);
  QObject::connect(&core, &Core::RECORDING_CHANGED, &levels, &AudioLevels::set_active);
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, &sfx, &Sfx::update);
  QObject::connect(&core, &Core::RECORDING_CHANGED, &sfx, &Sfx::play_toggle);
  // Publish after the connections exist, so the initial settings are not lost.
  QMetaObject::invokeMethod(setting, "publish");
  QObject::connect(&core, &Core::FAILED, &app, [&app](const QString& reason) {
    qCCritical(lcMain) << reason;
    app.exit(1);
  });
  if (!core.start()) {
    return 1;
  }

  // Splash stays until both APIs are ready; a failed API aborts the start.
  QEventLoop starting;
  QObject::connect(&core, &Core::READY, &starting, &QEventLoop::quit);
  QObject::connect(&core, &Core::FAILED, &starting, [&starting]() { starting.exit(1); });
  if (starting.exec() != 0) {
    return 1;
  }
  fade_out(splash);

  engine.loadFromModule("Gladys", "Overlay");
  if (engine.rootObjects().isEmpty()) {
    qCCritical(lcMain) << "failed to load overlay";
    return 1;
  }
  QObject* overlay = engine.rootObjects().last();
  auto* overlay_window = qobject_cast<QWindow*>(overlay);
  if (!overlay_window) {
    qCCritical(lcMain) << "overlay root is not a window";
    return 1;
  }
  // Position, Overlay Size and Screen: current values now, then every change.
  auto apply_appearance = [overlay, overlay_window](const QVariantMap& s) {
    overlay->setProperty("placement", s.value("position"));
    overlay->setProperty("overlaySize", s.value("overlaySize"));
    overlay_window->setScreen(screen_named(s.value("screen").toString()));
  };
  QVariantMap current;
  QMetaObject::invokeMethod(
    setting, "snapshot", Qt::BlockingQueuedConnection, Q_RETURN_ARG(QVariantMap, current));
  apply_appearance(current);
  sfx.update(current);
  toggle->set_profile(current.value("hotkeyProfile").toString());
  QObject::connect(setting, &Setting::SETTINGS_CHANGED, overlay, apply_appearance);
  remove_x11_shadow(overlay_window->winId());
#ifdef __APPLE__
  configure_macos_overlay(overlay_window->winId());
#endif
#ifndef _WIN32  // Windows: the global hook needs no focus; activating steals it
  overlay_window->requestActivate();  // workaround: focus once so the hotkey is handled
#endif

  // Created after the overlay so the tray never appears during splash.
  const qsizetype roots_before = engine.rootObjects().size();
  engine.loadFromModule("Gladys", "FileTranscription");
  if (engine.rootObjects().size() == roots_before) {
    qCCritical(lcMain) << "failed to load file transcription window";
    return 1;
  }
  auto* file_window = qobject_cast<QWindow*>(engine.rootObjects().last());
  if (!file_window) {
    qCCritical(lcMain) << "file transcription root is not a window";
    return 1;
  }
  Tray* tray = new Tray(&app);
  QObject::connect(tray, &Tray::SETTINGS_REQUESTED, overlay, [overlay]() {
    QMetaObject::invokeMethod(overlay, "openSettings");
  });
  QObject::connect(tray, &Tray::FILE_TRANSCRIPTION_REQUESTED, file_window,
    [file_window, overlay_window]() {
      file_window->setScreen(overlay_window->screen());  // same screen as the overlay
      QMetaObject::invokeMethod(file_window, "open");
    });

  QObject::connect(
    &core, &Core::RECORDING_CHANGED, &app, [overlay, overlay_window](bool recording) {
      qCInfo(lcToggle) << (recording ? "window open" : "window close");
      overlay->setProperty("recording", recording);
#ifndef _WIN32
      overlay_window->requestActivate();
#endif
    });
  QObject::connect(&core, &Core::PROCESSING_CHANGED, overlay, [overlay](bool processing) {
    overlay->setProperty("processing", processing);
  });

#ifndef _WIN32
  if (pipe(g_signal_pipe) != 0) {
    qCCritical(lcMain) << "failed to create signal pipe";
    return 1;
  }
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);
  auto* signalNotifier = new QSocketNotifier(g_signal_pipe[0], QSocketNotifier::Read, &app);
  QObject::connect(signalNotifier, &QSocketNotifier::activated, &app, []() {
    char c;
    (void)!read(g_signal_pipe[0], &c, 1);
    QApplication::quit();
  });
#endif

  return app.exec();
}
