#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDebug>
#include <QFile>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QTemporaryDir>
#include <QWindow>

#include <KGlobalAccel>
#include <LayerShellQt/Window>

#include "ActionRunner.h"
#include "ConfigManager.h"
#include "EiKeyInjector.h"
#include "SelectionMonitor.h"
#include "TintedIconProvider.h"
#include "TrayController.h"

static void applyLayerConfig(LayerShellQt::Window *layerWin, const KPopSettings &settings)
{
  if (!layerWin) {
    return;
  }
  layerWin->setScope(QStringLiteral("kpop-popup"));
  layerWin->setLayer(
    settings.layerLevel == QStringLiteral("top")
      ? LayerShellQt::Window::LayerTop
      : LayerShellQt::Window::LayerOverlay
  );
  layerWin->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);

  LayerShellQt::Window::Anchors anchors;
  anchors.setFlag(LayerShellQt::Window::AnchorTop);
  anchors.setFlag(LayerShellQt::Window::AnchorLeft);
  layerWin->setAnchors(anchors);
  layerWin->setExclusiveZone(-1);
}

static int runSmokeTest(QApplication &app)
{
  auto fail = [](const char *msg) {
    qCritical("kpop smoke-test FAILED: %s", msg);
    return 1;
  };

  QTemporaryDir tmpDir;
  if (!tmpDir.isValid()) {
    return fail("Could not create temporary config directory");
  }
  qputenv("XDG_CONFIG_HOME", tmpDir.path().toUtf8());

  ConfigManager configManager;
  const QString testCfg = qEnvironmentVariable("KPOP_TEST_CONFIG");
  if (!testCfg.isEmpty() && QFile::exists(testCfg)) {
    if (!configManager.loadFromFile(testCfg)) {
      return fail("ConfigManager::loadFromFile failed");
    }
  }
  if (configManager.extensions().isEmpty()) {
    return fail("No extensions loaded");
  }

  // Test custom action CRUD
  if (!configManager.addCustomAction(
        QStringLiteral("Smoke Test Action"),
        QStringLiteral("Smoke"),
        QStringLiteral("shell"),
        QStringLiteral("echo ok"),
        QString(),
        QStringLiteral("copy"),
        false)) {
    return fail("addCustomAction failed");
  }
  if (!configManager.updateCustomAction(
        QStringLiteral("custom-smoke-test-action"),
        QStringLiteral("Smoke Updated"),
        QStringLiteral("Smoke2"),
        QStringLiteral("url"),
        QStringLiteral("https://example.org/?q={{QUERY}}"),
        QStringLiteral("^test$"),
        QStringLiteral("open"),
        true)) {
    return fail("updateCustomAction failed");
  }
  if (!configManager.removeCustomAction(QStringLiteral("custom-smoke-test-action"))) {
    return fail("removeCustomAction failed");
  }

  // Test built-in transforms
  if (ActionRunner::runBuiltinTransform(QStringLiteral("uppercase"), QStringLiteral("kpop")) != QStringLiteral("KPOP")) {
    return fail("uppercase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("lowercase"), QStringLiteral("KPOP")) != QStringLiteral("kpop")) {
    return fail("lowercase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("titlecase"), QStringLiteral("hello kde")) != QStringLiteral("Hello Kde")) {
    return fail("titlecase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("camelcase"), QStringLiteral("hello_kde-plasma")) != QStringLiteral("helloKdePlasma")) {
    return fail("camelcase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("markdown_code"), QStringLiteral("x")) != QStringLiteral("`x`")) {
    return fail("markdown_code transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("json_minify"), QStringLiteral("{ \"a\": 1 }")) != QStringLiteral("{\"a\":1}")) {
    return fail("json_minify transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("url_decode"), QStringLiteral("hello%20kde")) != QStringLiteral("hello kde")) {
    return fail("url_decode transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("url_encode"), QStringLiteral("hello kde")) != QStringLiteral("hello%20kde")) {
    return fail("url_encode transform mismatch");
  }

  // Test smart detector matching
  EiKeyInjector keyInjector;
  SelectionMonitor monitor(&configManager);
  ActionRunner runner(&configManager, &keyInjector);

  auto hasMatch = [&](const QString &text, const QString &id) {
    const QVariantList list = runner.matchingActions(text);
    for (const QVariant &v : list) {
      if (v.toMap().value(QStringLiteral("id")).toString() == id) {
        return true;
      }
    }
    return false;
  };
  if (!hasMatch(QStringLiteral("https://kde.org"), QStringLiteral("detect-url"))) {
    return fail("detect-url did not match");
  }
  if (!hasMatch(QStringLiteral("user@kde.org"), QStringLiteral("detect-email"))) {
    return fail("detect-email did not match");
  }
  if (!hasMatch(QStringLiteral("#1D99F3"), QStringLiteral("detect-hex"))) {
    return fail("detect-hex did not match");
  }
  if (!hasMatch(QStringLiteral("1765390000"), QStringLiteral("detect-timestamp"))) {
    return fail("detect-timestamp did not match");
  }
  if (!hasMatch(QStringLiteral("{\"kpop\":true}"), QStringLiteral("tx-json-minify"))) {
    return fail("tx-json-minify did not match");
  }
  if (!hasMatch(QStringLiteral("hello%20world"), QStringLiteral("tx-url-decode"))) {
    return fail("tx-url-decode did not match");
  }
  if (runner.executeAction(QStringLiteral("tx-count"), QStringLiteral("hello kde plasma")) != QStringLiteral("3w · 16c · 1L")) {
    return fail("word_count mismatch");
  }

  // Test bundled App Icon & 4 Light/Dark Tray Icon SVGs
  for (const QString &res : {
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-light.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-dark.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-light.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-dark.svg")}) {
    if (QIcon(res).pixmap(QSize(22, 22)).isNull()) {
      return fail("Bundled app/tray SVG icon failed to render");
    }
  }

  // Test TintedIconProvider
  auto *provider = new TintedIconProvider();
  for (const QString &icon : {QStringLiteral("markdown"), QStringLiteral("count"), QStringLiteral("dots-vertical")}) {
    QSize outSize;
    const QImage img = provider->requestImage(icon + QStringLiteral("/eff0f1"), &outSize, QSize(32, 32));
    if (img.isNull() || img.width() != 32 || img.height() != 32) {
      delete provider;
      return fail("TintedIconProvider returned invalid image");
    }
  }

  // Test QML module loading (PopBar + SettingsWindow)
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), provider);
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("selectionMonitor"), &monitor);
  engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &runner);

  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("PopBar"));
  if (engine.rootObjects().size() != 1) {
    return fail("Failed to load PopBar QML");
  }
  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("SettingsWindow"));
  if (engine.rootObjects().size() != 2) {
    return fail("Failed to load SettingsWindow QML");
  }

  // Test TrayController creation & clean teardown
  {
    TrayController tray(&configManager, &monitor);
    app.processEvents();
  }

  qInfo("kpop smoke-test PASSED");
  return 0;
}

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("kpop"));
  app.setApplicationDisplayName(QStringLiteral("KPop"));
  app.setOrganizationDomain(QStringLiteral("kde.org"));
  app.setDesktopFileName(QStringLiteral("org.kde.kpop"));
  app.setWindowIcon(
    QIcon::fromTheme(
      QStringLiteral("org.kde.kpop"),
      QIcon(QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"))
    )
  );
  app.setQuitOnLastWindowClosed(false);

  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
  }

  for (int i = 1; i < argc; ++i) {
    if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--smoke-test")) {
      return runSmokeTest(app);
    }
  }

  // Single-instance guard: if kpop is already running, open its Settings window and exit
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (bus.isConnected() && !bus.registerService(QStringLiteral("org.kde.kpop"))) {
    QDBusInterface existing(
      QStringLiteral("org.kde.kpop"),
      QStringLiteral("/KPop"),
      QStringLiteral("org.kde.kpop.Daemon"),
      bus
    );
    if (existing.isValid()) {
      existing.call(QStringLiteral("openSettings"));
    }
    return 0;
  }

  ConfigManager configManager;
  EiKeyInjector keyInjector;
  SelectionMonitor monitor(&configManager);
  ActionRunner runner(&configManager, &keyInjector);
  QObject::connect(
    &runner,
    &ActionRunner::clipboardWritten,
    &monitor,
    &SelectionMonitor::recordObservedClipboard
  );

  TrayController tray(&configManager, &monitor);

  // Register D-Bus object so the KWin 6 helper script can report cursorPos & active window class
  bus.registerObject(
    QStringLiteral("/KPop"),
    &monitor,
    QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals
  );

  // Global shortcut via KGlobalAccel (live-updated on configReloaded)
  auto *triggerAction = new QAction(&app);
  triggerAction->setObjectName(QStringLiteral("trigger-kpop-bar"));
  triggerAction->setText(QStringLiteral("Show %1 Selection Bar").arg(configManager.settings().appName));
  auto syncGlobalShortcut = [&configManager, triggerAction]() {
    const QList<QKeySequence> seqs = configManager.shortcutEnabled()
      ? QList<QKeySequence>{QKeySequence(configManager.shortcutFallback())}
      : QList<QKeySequence>{};
    KGlobalAccel::self()->setShortcut(triggerAction, seqs, KGlobalAccel::NoAutoloading);
  };
  syncGlobalShortcut();
  QObject::connect(&configManager, &ConfigManager::configReloaded, triggerAction, syncGlobalShortcut);
  QObject::connect(triggerAction, &QAction::triggered, &monitor, &SelectionMonitor::triggerManually);

  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), new TintedIconProvider());
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("selectionMonitor"), &monitor);
  engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &runner);

  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("PopBar"));
  if (engine.rootObjects().isEmpty()) {
    return -1;
  }

  auto *popupWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
  if (popupWindow) {
    popupWindow->create();
    applyLayerConfig(LayerShellQt::Window::get(popupWindow), configManager.settings());

    QObject::connect(&configManager, &ConfigManager::configReloaded, popupWindow, [&configManager, popupWindow]() {
      applyLayerConfig(LayerShellQt::Window::get(popupWindow), configManager.settings());
    });

    QObject::connect(
      &monitor,
      &SelectionMonitor::popupRequested,
      popupWindow,
      [&configManager, popupWindow](const QString &, int cursorX, int cursorY) {
        if (auto *layerWin = LayerShellQt::Window::get(popupWindow)) {
          QScreen *scr = QGuiApplication::screenAt(QPoint(cursorX, cursorY));
          if (!scr) {
            scr = QGuiApplication::primaryScreen();
          }
          if (scr) {
            popupWindow->setScreen(scr);
          }

          const QRect geom = scr ? scr->geometry() : QRect(0, 0, 1920, 1080);
          const QRect avail = scr ? scr->availableGeometry() : geom;
          const int localCursorX = cursorX - geom.x();
          const int localCursorY = cursorY - geom.y();
          const int width = qMax(popupWindow->width(), 320);
          const int height = qMax(popupWindow->height(), 86);
          const int offsetY = configManager.settings().cursorOffsetY;

          const int minX = (avail.x() - geom.x()) + 12;
          const int maxX = qMax(minX, (avail.x() - geom.x()) + avail.width() - width - 12);
          const int minY = (avail.y() - geom.y()) + 12;
          const int maxY = qMax(minY, (avail.y() - geom.y()) + avail.height() - height - 12);

          int preferredY = localCursorY - height - offsetY;
          if (preferredY < minY) {
            preferredY = localCursorY + offsetY;
          }

          const int x = qBound(minX, localCursorX - width / 2, maxX);
          const int y = qBound(minY, preferredY, maxY);
          layerWin->setMargins(QMargins(x, y, 0, 0));
        }
        popupWindow->show();
        popupWindow->update();
      }
    );
  }

  // Load SettingsWindow as a normal desktop window (never attached to LayerShellQt)
  QWindow *settingsWindow = nullptr;
  auto showSettings = [&engine, &configManager, &settingsWindow]() {
    configManager.refreshAutostartState();
    if (!settingsWindow) {
      const qsizetype beforeCount = engine.rootObjects().size();
      engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("SettingsWindow"));
      if (engine.rootObjects().size() > beforeCount) {
        settingsWindow = qobject_cast<QWindow *>(engine.rootObjects().constLast());
      }
    }
    if (settingsWindow) {
      settingsWindow->show();
      settingsWindow->raise();
      settingsWindow->requestActivate();
    }
  };

  QObject::connect(&tray, &TrayController::openSettingsRequested, &app, showSettings);
  QObject::connect(&monitor, &SelectionMonitor::openSettingsRequested, &app, showSettings);

  return app.exec();
}
