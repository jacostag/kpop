#include <QAction>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScreen>

#include <KGlobalAccel>
#include <LayerShellQt/Shell>
#include <LayerShellQt/Window>

#include "ActionRunner.h"
#include "ConfigManager.h"
#include "EiKeyInjector.h"
#include "SelectionMonitor.h"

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
  QGuiApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("kpop"));
  app.setApplicationDisplayName(QStringLiteral("KPop"));
  app.setOrganizationDomain(QStringLiteral("kde.org"));
  app.setQuitOnLastWindowClosed(false);

  // Enable wlr-layer-shell-unstable-v1 integration before creating popup windows
  LayerShellQt::Shell::useLayerShell();

  ConfigManager configManager;
  EiKeyInjector keyInjector;
  SelectionMonitor monitor(&configManager);
  ActionRunner runner(&configManager, &keyInjector);

  // Register D-Bus object so the KWin 6 helper script can report cursorPos & active window class
  QDBusConnection bus = QDBusConnection::sessionBus();
  bus.registerService(QStringLiteral("org.kde.kpop"));
  bus.registerObject(
    QStringLiteral("/KPop"),
    &monitor,
    QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals
  );

  // Global shortcut fallback via KGlobalAccel
  auto *triggerAction = new QAction(&app);
  triggerAction->setObjectName(QStringLiteral("trigger-kpop-bar"));
  triggerAction->setText(QStringLiteral("Show %1 Selection Bar").arg(configManager.settings().appName));
  KGlobalAccel::self()->setGlobalShortcut(
    triggerAction,
    QKeySequence(configManager.settings().shortcutFallback)
  );
  QObject::connect(triggerAction, &QAction::triggered, &monitor, &SelectionMonitor::triggerManually);

  QQmlApplicationEngine engine;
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
          const QScreen *scr = QGuiApplication::primaryScreen();
          const QRect screen = scr ? scr->availableGeometry() : QRect(0, 0, 1920, 1080);
          const int width = qMax(popupWindow->width(), 320);
          const int height = qMax(popupWindow->height(), 46);
          const int offsetY = configManager.settings().cursorOffsetY;
          const int x = qBound(12, cursorX - width / 2, qMax(12, screen.width() - width - 12));
          const int y = qBound(12, cursorY - height - offsetY, qMax(12, screen.height() - height - 12));
          layerWin->setMargins(QMargins(x, y, 0, 0));
        }
        popupWindow->show();
        popupWindow->update();
      }
    );
  }

  return app.exec();
}
