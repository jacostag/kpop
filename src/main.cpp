#include <memory>

#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QProcess>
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
#include "UpdateChecker.h"

namespace {
class SettingsBridge : public QObject
{
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.kde.kpop.Settings")

public:
  explicit SettingsBridge(QWindow *window, QObject *parent = nullptr)
    : QObject(parent)
    , m_window(window)
  {
  }

public Q_SLOTS:
  void raiseWindow()
  {
    if (!m_window) {
      return;
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
  }

private:
  QWindow *m_window = nullptr;
};

void applyLayerConfig(LayerShellQt::Window *layerWin, const KPopSettings &settings)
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

void launchSettingsProcess()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (bus.isConnected()) {
    QDBusInterface existing(
      QStringLiteral("org.kde.kpop.Settings"),
      QStringLiteral("/Settings"),
      QStringLiteral("org.kde.kpop.Settings"),
      bus
    );
    if (existing.isValid()) {
      existing.call(QStringLiteral("raiseWindow"));
      return;
    }
  }
  QProcess::startDetached(
    QCoreApplication::applicationFilePath(),
    {QStringLiteral("--settings")}
  );
}

QStringList fetchDaemonRecentWindowClasses()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return {};
  }
  QDBusInterface daemon(
    QStringLiteral("org.kde.kpop"),
    QStringLiteral("/KPop"),
    QStringLiteral("org.kde.kpop.Daemon"),
    bus
  );
  if (!daemon.isValid()) {
    return {};
  }
  daemon.setTimeout(300);
  const QDBusReply<QStringList> reply = daemon.call(QStringLiteral("recentWindowClasses"));
  return reply.isValid() ? reply.value() : QStringList{};
}

int runSettingsProcess(QApplication &app)
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (bus.isConnected() && !bus.registerService(QStringLiteral("org.kde.kpop.Settings"))) {
    QDBusInterface existing(
      QStringLiteral("org.kde.kpop.Settings"),
      QStringLiteral("/Settings"),
      QStringLiteral("org.kde.kpop.Settings"),
      bus
    );
    if (existing.isValid()) {
      existing.call(QStringLiteral("raiseWindow"));
    }
    return 0;
  }

  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
  }
  app.setQuitOnLastWindowClosed(true);

  ConfigManager configManager(false);
  UpdateChecker updateChecker;
  const QStringList recentClasses = fetchDaemonRecentWindowClasses();

  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), new TintedIconProvider());
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
  engine.rootContext()->setContextProperty(QStringLiteral("recentWindowClasses"), recentClasses);

  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("SettingsWindow"));
  if (engine.rootObjects().isEmpty()) {
    return -1;
  }

  auto *settingsWindow = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
  if (!settingsWindow) {
    return -1;
  }

  SettingsBridge bridge(settingsWindow);
  if (bus.isConnected()) {
    bus.registerObject(
      QStringLiteral("/Settings"),
      &bridge,
      QDBusConnection::ExportAllSlots
    );
  }

  settingsWindow->show();
  settingsWindow->raise();
  settingsWindow->requestActivate();
  return app.exec();
}

int runSmokeTest(QApplication &app)
{
  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
  }

  auto fail = [](const char *msg) {
    qCritical("kpop smoke-test FAILED: %s", msg);
    return 1;
  };

  QTemporaryDir tmpDir;
  if (!tmpDir.isValid()) {
    return fail("Could not create temporary config directory");
  }
  qputenv("XDG_CONFIG_HOME", tmpDir.path().toUtf8());

  ConfigManager configManager(false);
  const QString testCfg = qEnvironmentVariable("KPOP_TEST_CONFIG");
  if (!testCfg.isEmpty() && QFile::exists(testCfg)) {
    if (!configManager.loadFromFile(testCfg)) {
      return fail("ConfigManager::loadFromFile failed");
    }
  }
  if (configManager.extensions().isEmpty()) {
    return fail("No extensions loaded");
  }

  // Test XDG autostart enable/disable
  const QString autostartPath = tmpDir.path() + QStringLiteral("/autostart/org.kde.kpop.desktop");
  if (!configManager.setAutostartEnabled(true)
      || !configManager.autostartEnabled()
      || !QFile::exists(autostartPath)) {
    return fail("setAutostartEnabled(true) failed");
  }
  configManager.refreshAutostartState();
  if (!configManager.autostartEnabled()) {
    return fail("refreshAutostartState did not detect autostart desktop file");
  }
  if (!configManager.setAutostartEnabled(false)
      || configManager.autostartEnabled()
      || QFile::exists(autostartPath)) {
    return fail("setAutostartEnabled(false) failed");
  }

  // Test GitHub release version comparator
  if (!UpdateChecker::isNewerVersion(QStringLiteral("v0.1.5"), QStringLiteral("0.1.4"))
      || !UpdateChecker::isNewerVersion(QStringLiteral("v0.2.0"), QStringLiteral("0.1.9"))
      || !UpdateChecker::isNewerVersion(QStringLiteral("1.0.0"), QStringLiteral("0.9.9"))
      || UpdateChecker::isNewerVersion(QStringLiteral("v0.1.4"), QStringLiteral("0.1.4"))
      || UpdateChecker::isNewerVersion(QStringLiteral("v0.1.3"), QStringLiteral("0.1.4"))) {
    return fail("UpdateChecker::isNewerVersion mismatch");
  }

  // Test per-file custom action CRUD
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
  const QString smokeActionPath = configManager.customActionsDir()
    + QStringLiteral("/custom-smoke-test-action.json");
  if (!QFile::exists(smokeActionPath)) {
    return fail("addCustomAction did not create per-file JSON");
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
  if (!QFile::exists(smokeActionPath)) {
    return fail("updateCustomAction lost per-file JSON");
  }
  if (!configManager.removeCustomAction(QStringLiteral("custom-smoke-test-action"))) {
    return fail("removeCustomAction failed");
  }
  if (QFile::exists(smokeActionPath)) {
    return fail("removeCustomAction did not delete per-file JSON");
  }

  // Test v3 -> v4 inline custom action migration into per-file actions/
  {
    QTemporaryDir migrateTmp;
    if (!migrateTmp.isValid()) {
      return fail("Could not create migration temp dir");
    }
    qputenv("XDG_CONFIG_HOME", migrateTmp.path().toUtf8());
    const QString kpopDir = migrateTmp.path() + QStringLiteral("/kpop");
    QDir().mkpath(kpopDir);
    QFile v3File(kpopDir + QStringLiteral("/extensions.json"));
    if (!v3File.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      return fail("Could not write v3 migration fixture");
    }
    v3File.write(
      "{\"schemaVersion\":3,\"actions\":["
      "{\"id\":\"core-copy\",\"name\":\"Copy\",\"shortLabel\":\"Copy\",\"category\":\"core\","
      "\"enabled\":true,\"iconOnly\":true,\"iconKey\":\"copy\",\"executionKind\":\"clipboard_copy\","
      "\"payload\":\"\",\"outputBehavior\":\"copy\"},"
      "{\"id\":\"custom-legacy-test\",\"name\":\"Legacy Test\",\"shortLabel\":\"Legacy\","
      "\"category\":\"custom\",\"enabled\":true,\"iconKey\":\"command\",\"executionKind\":\"shell\","
      "\"payload\":\"echo hi\",\"outputBehavior\":\"copy\"}"
      "]}"
    );
    v3File.close();

    ConfigManager migratedMgr(false);
    const QString migratedPath = migratedMgr.customActionsDir() + QStringLiteral("/custom-legacy-test.json");
    if (!QFile::exists(migratedPath)) {
      return fail("v3 -> v4 migration did not create custom-legacy-test.json");
    }
    qputenv("XDG_CONFIG_HOME", tmpDir.path().toUtf8());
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

  // Test TintedIconProvider (bundled SVGs + theme icon lookup)
  auto *provider = new TintedIconProvider();
  for (const QString &icon : {
         QStringLiteral("markdown/eff0f1"),
         QStringLiteral("count/eff0f1"),
         QStringLiteral("dots-vertical/eff0f1"),
         QStringLiteral("theme/edit-copy/eff0f1")}) {
    QSize outSize;
    const QImage img = provider->requestImage(icon, &outSize, QSize(32, 32));
    if (img.isNull() || img.width() != 32 || img.height() != 32) {
      delete provider;
      return fail("TintedIconProvider returned invalid image");
    }
  }

  // Test QML module loading (pure QtQuick PopBar + Kirigami SettingsWindow)
  UpdateChecker updateChecker;
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), provider);
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("selectionMonitor"), &monitor);
  engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &runner);
  engine.rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
  engine.rootContext()->setContextProperty(QStringLiteral("recentWindowClasses"), QStringList{});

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
}

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("kpop"));
  app.setApplicationDisplayName(QStringLiteral("KPop"));
  app.setApplicationVersion(QStringLiteral(KPOP_VERSION));
  app.setOrganizationDomain(QStringLiteral("kde.org"));
  app.setDesktopFileName(QStringLiteral("org.kde.kpop"));
  app.setWindowIcon(
    QIcon::fromTheme(
      QStringLiteral("org.kde.kpop"),
      QIcon(QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"))
    )
  );
  app.setQuitOnLastWindowClosed(false);

  for (int i = 1; i < argc; ++i) {
    const QString arg = QString::fromLocal8Bit(argv[i]);
    if (arg == QStringLiteral("--smoke-test")) {
      return runSmokeTest(app);
    }
    if (arg == QStringLiteral("--settings")) {
      return runSettingsProcess(app);
    }
  }

  // Single-instance guard: if kpop daemon is already running, open Settings and exit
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
    } else {
      launchSettingsProcess();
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

  // Register D-Bus object so the KWin 6 helper script and Settings process can talk to daemon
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

  // Daemon only loads pure QtQuick PopBar (never QQC2 desktop style or Kirigami)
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
    popupWindow->setPersistentSceneGraph(false);
    popupWindow->create();
    applyLayerConfig(LayerShellQt::Window::get(popupWindow), configManager.settings());

    QObject::connect(&configManager, &ConfigManager::configReloaded, popupWindow, [&configManager, popupWindow]() {
      applyLayerConfig(LayerShellQt::Window::get(popupWindow), configManager.settings());
    });

    auto lastAnchor = std::make_shared<QPoint>();
    auto hasAnchor = std::make_shared<bool>(false);

    auto positionPopup = [&configManager, popupWindow, lastAnchor, hasAnchor](bool allowScreenSwitch) {
      if (!*hasAnchor) {
        return;
      }
      auto *layerWin = LayerShellQt::Window::get(popupWindow);
      if (!layerWin) {
        return;
      }

      const int anchorX = lastAnchor->x();
      const int anchorY = lastAnchor->y();
      QScreen *scr = QGuiApplication::screenAt(QPoint(anchorX, anchorY));
      if (!scr) {
        scr = QGuiApplication::primaryScreen();
      }
      if (scr && popupWindow->screen() != scr) {
        if (allowScreenSwitch && popupWindow->isVisible()) {
          popupWindow->hide();
        }
        popupWindow->setScreen(scr);
      }

      const QRect geom = scr ? scr->geometry() : QRect(0, 0, 1920, 1080);
      const QRect avail = scr ? scr->availableGeometry() : geom;
      const int localX = anchorX - geom.x();
      const int localY = anchorY - geom.y();
      const int width = popupWindow->width() > 0 ? popupWindow->width() : 240;
      const int height = popupWindow->height() > 0 ? popupWindow->height() : 76;
      const int offsetY = configManager.settings().cursorOffsetY;
      constexpr int kTooltipAreaHeight = 28;
      constexpr int kBarBottomMargin = 6;

      const int minX = (avail.x() - geom.x()) + 8;
      const int maxX = qMax(minX, (avail.x() - geom.x()) + avail.width() - width - 8);
      const int minY = (avail.y() - geom.y()) + 4;
      const int maxY = qMax(minY, (avail.y() - geom.y()) + avail.height() - height - 4);

      int preferredY = localY - (height - kBarBottomMargin) - offsetY;
      if (preferredY + kTooltipAreaHeight < minY) {
        preferredY = localY + offsetY - kTooltipAreaHeight;
      }

      const int x = qBound(minX, localX - width / 2, maxX);
      const int y = qBound(minY, preferredY, maxY);
      layerWin->setMargins(QMargins(x, y, 0, 0));
    };

    QObject::connect(popupWindow, &QWindow::widthChanged, popupWindow, [&monitor, popupWindow, positionPopup]() {
      if (monitor.visible() && popupWindow->isVisible()) {
        positionPopup(false);
        popupWindow->update();
      }
    });
    QObject::connect(popupWindow, &QWindow::heightChanged, popupWindow, [&monitor, popupWindow, positionPopup]() {
      if (monitor.visible() && popupWindow->isVisible()) {
        positionPopup(false);
        popupWindow->update();
      }
    });

    QObject::connect(&monitor, &SelectionMonitor::visibleChanged, popupWindow, [&monitor, popupWindow]() {
      if (!monitor.visible()) {
        popupWindow->hide();
        popupWindow->releaseResources();
      }
    });

    QObject::connect(
      &monitor,
      &SelectionMonitor::popupRequested,
      popupWindow,
      [popupWindow, lastAnchor, hasAnchor, positionPopup](const QString &, int anchorX, int anchorY) {
        *lastAnchor = QPoint(anchorX, anchorY);
        *hasAnchor = true;
        positionPopup(true);
        if (!popupWindow->isVisible()) {
          popupWindow->show();
        }
        popupWindow->update();
      }
    );
  }

  // Launch Settings in a dedicated child process so closing it returns 100% of Kirigami RAM to OS
  QObject::connect(&tray, &TrayController::openSettingsRequested, &app, launchSettingsProcess);
  QObject::connect(&monitor, &SelectionMonitor::openSettingsRequested, &app, launchSettingsProcess);

  return app.exec();
}

#include "main.moc"
