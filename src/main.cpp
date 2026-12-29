#include <cstdio>
#include <memory>
#include <optional>

#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QIcon>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QWindow>

#include <KGlobalAccel>
#include <KWindowEffects>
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

std::optional<int> dispatchCliCommand(int argc, char *argv[])
{
  if (argc < 2) {
    return std::nullopt;
  }

  const QString flag = QString::fromLocal8Bit(argv[1]);
  QString method;
  QVariantList args;

  if (flag == QStringLiteral("--trigger")) {
    method = QStringLiteral("triggerManually");
  } else if (flag == QStringLiteral("--trigger-text")) {
    if (argc < 3) {
      std::fprintf(stderr, "kpop: --trigger-text requires a text argument\n");
      return 1;
    }
    method = QStringLiteral("triggerWithText");
    args << QString::fromLocal8Bit(argv[2]);
  } else if (flag == QStringLiteral("--dismiss")) {
    method = QStringLiteral("dismiss");
  } else if (flag == QStringLiteral("--toggle")) {
    method = QStringLiteral("toggleAutoPopup");
  } else if (flag == QStringLiteral("--enable")) {
    method = QStringLiteral("setAutoPopupEnabled");
    args << true;
  } else if (flag == QStringLiteral("--disable")) {
    method = QStringLiteral("setAutoPopupEnabled");
    args << false;
  } else if (flag == QStringLiteral("--reload")) {
    method = QStringLiteral("reloadConfig");
  } else if (flag == QStringLiteral("--run")) {
    if (argc < 3) {
      std::fprintf(stderr, "kpop: --run requires an action id\n");
      return 1;
    }
    method = QStringLiteral("runAction");
    args << QString::fromLocal8Bit(argv[2]);
  } else if (flag == QStringLiteral("--run-text")) {
    if (argc < 4) {
      std::fprintf(stderr, "kpop: --run-text requires an action id and text\n");
      return 1;
    }
    method = QStringLiteral("runActionOnText");
    args << QString::fromLocal8Bit(argv[2]) << QString::fromLocal8Bit(argv[3]);
  } else if (flag == QStringLiteral("--quit")) {
    method = QStringLiteral("quit");
  } else {
    return std::nullopt;
  }

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    std::fprintf(stderr, "kpop: D-Bus session bus is not connected\n");
    return 1;
  }
  QDBusInterface daemon(
    QStringLiteral("org.kde.kpop"),
    QStringLiteral("/KPop"),
    QStringLiteral("org.kde.kpop.Daemon"),
    bus
  );
  if (!daemon.isValid()) {
    std::fprintf(stderr, "kpop: daemon is not running\n");
    return 1;
  }
  daemon.setTimeout(1000);
  const QDBusMessage reply = daemon.callWithArgumentList(QDBus::Block, method, args);
  if (reply.type() == QDBusMessage::ErrorMessage) {
    std::fprintf(stderr, "kpop: D-Bus call failed: %s\n", qPrintable(reply.errorMessage()));
    return 1;
  }
  return 0;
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
  ActionRunner actionRunner(&configManager, nullptr);
  UpdateChecker updateChecker;
  const QStringList recentClasses = fetchDaemonRecentWindowClasses();

  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), new TintedIconProvider());
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &actionRunner);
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
    if (arg == QStringLiteral("--settings")) {
      return runSettingsProcess(app);
    }
  }
  if (const auto cliResult = dispatchCliCommand(argc, argv)) {
    return *cliResult;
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
    KWindowEffects::enableBlurBehind(popupWindow, true);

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
  QObject::connect(
    &monitor,
    &SelectionMonitor::actionRequested,
    &runner,
    [&runner](const QString &actionId, const QString &text) {
      runner.executeAction(actionId, text);
    }
  );
  QObject::connect(&monitor, &SelectionMonitor::quitRequested, &app, &QCoreApplication::quit);

  return app.exec();
}

#include "main.moc"
