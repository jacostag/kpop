#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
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

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("kpop"));
  app.setApplicationDisplayName(QStringLiteral("KPop"));
  app.setOrganizationDomain(QStringLiteral("kde.org"));
  app.setDesktopFileName(QStringLiteral("org.kde.kpop"));
  app.setQuitOnLastWindowClosed(false);

  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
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
