#include "TrayController.h"

#include "ConfigManager.h"
#include "SelectionMonitor.h"

#include <KStatusNotifierItem>
#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QPalette>

TrayController::TrayController(
  ConfigManager *configManager,
  SelectionMonitor *selectionMonitor,
  QObject *parent
)
  : QObject(parent)
  , m_config(configManager)
  , m_monitor(selectionMonitor)
{
  m_sni = new KStatusNotifierItem(QStringLiteral("kpop"), this);
  m_sni->setCategory(KStatusNotifierItem::ApplicationStatus);
  m_sni->setTitle(QStringLiteral("KPop"));
  m_sni->setStandardActionsEnabled(false);

  m_menu = new QMenu();
  m_enabledAction = m_menu->addAction(QStringLiteral("Enabled"));
  m_enabledAction->setCheckable(true);
  connect(m_enabledAction, &QAction::toggled, this, [this](bool checked) {
    if (m_config && m_config->autoPopupEnabled() != checked) {
      m_config->setAutoPopupEnabled(checked);
    }
  });

  QAction *showNowAction = m_menu->addAction(
    QIcon::fromTheme(QStringLiteral("edit-select-text")),
    QStringLiteral("Show Bar Now")
  );
  connect(showNowAction, &QAction::triggered, this, [this]() {
    if (m_monitor) {
      m_monitor->triggerManually();
    }
  });

  QAction *settingsAction = m_menu->addAction(
    QIcon::fromTheme(QStringLiteral("configure")),
    QStringLiteral("Settings…")
  );
  connect(settingsAction, &QAction::triggered, this, &TrayController::openSettingsRequested);

  m_menu->addSeparator();

  QAction *quitAction = m_menu->addAction(
    QIcon::fromTheme(QStringLiteral("application-exit")),
    QStringLiteral("Quit")
  );
  connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);

  m_sni->setContextMenu(m_menu);

  // Left-click toggles Enable/Disable immediately
  connect(m_sni, &KStatusNotifierItem::activateRequested, this, [this](bool, const QPoint &) {
    if (m_config) {
      m_config->setAutoPopupEnabled(!m_config->autoPopupEnabled());
    }
  });

  if (m_config) {
    connect(m_config, &ConfigManager::configReloaded, this, &TrayController::syncState);
  }
  if (qGuiApp) {
    qGuiApp->installEventFilter(this);
  }
  syncState();
}

TrayController::~TrayController() = default;

bool TrayController::eventFilter(QObject *watched, QEvent *event)
{
  if (watched == qGuiApp
      && (event->type() == QEvent::ApplicationPaletteChange
          || event->type() == QEvent::ThemeChange)) {
    syncState();
  }
  return QObject::eventFilter(watched, event);
}

bool TrayController::isDarkPanelTheme()
{
  const QColor bg = QGuiApplication::palette().color(QPalette::Window);
  return bg.lightness() < 128;
}

QIcon TrayController::loadTrayIcon(bool enabled, bool darkTheme)
{
  const QString path = enabled
    ? (darkTheme
         ? QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-dark.svg")
         : QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-light.svg"))
    : (darkTheme
         ? QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-dark.svg")
         : QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-light.svg"));

  const QIcon svgIcon(path);
  QIcon multiSize;
  for (const int sz : {16, 22, 32, 48}) {
    multiSize.addPixmap(svgIcon.pixmap(QSize(sz, sz)));
  }
  return multiSize.isNull() ? svgIcon : multiSize;
}

void TrayController::syncState()
{
  const bool enabled = !m_config || m_config->autoPopupEnabled();
  const bool darkTheme = isDarkPanelTheme();

  if (m_enabledAction && m_enabledAction->isChecked() != enabled) {
    m_enabledAction->blockSignals(true);
    m_enabledAction->setChecked(enabled);
    m_enabledAction->blockSignals(false);
  }

  const QIcon trayIcon = loadTrayIcon(enabled, darkTheme);
  m_sni->setIconByPixmap(trayIcon);
  m_sni->setToolTipIconByPixmap(trayIcon);

  if (enabled) {
    m_sni->setStatus(KStatusNotifierItem::Active);
    m_sni->setToolTipTitle(QStringLiteral("KPop — Active"));
    m_sni->setToolTipSubTitle(QStringLiteral("Left-click to pause · Right-click for Settings"));
  } else {
    m_sni->setStatus(KStatusNotifierItem::Passive);
    m_sni->setToolTipTitle(QStringLiteral("KPop — Paused"));
    m_sni->setToolTipSubTitle(QStringLiteral("Left-click to resume · Right-click for Settings"));
  }
}
