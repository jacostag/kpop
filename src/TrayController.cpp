#include "TrayController.h"

#include "ConfigManager.h"
#include "SelectionMonitor.h"

#include <KStatusNotifierItem>
#include <QAction>
#include <QCoreApplication>
#include <QIcon>
#include <QMenu>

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
  syncState();
}

TrayController::~TrayController()
{
  delete m_menu;
}

void TrayController::syncState()
{
  const bool enabled = !m_config || m_config->autoPopupEnabled();

  if (m_enabledAction && m_enabledAction->isChecked() != enabled) {
    m_enabledAction->blockSignals(true);
    m_enabledAction->setChecked(enabled);
    m_enabledAction->blockSignals(false);
  }

  if (enabled) {
    m_sni->setIconByName(QStringLiteral("edit-select-text"));
    m_sni->setStatus(KStatusNotifierItem::Active);
    m_sni->setToolTip(
      QStringLiteral("edit-select-text"),
      QStringLiteral("KPop — Active"),
      QStringLiteral("Left-click to pause · Right-click for Settings")
    );
  } else {
    m_sni->setIconByName(QStringLiteral("notifications-disabled"));
    m_sni->setStatus(KStatusNotifierItem::Passive);
    m_sni->setToolTip(
      QStringLiteral("notifications-disabled"),
      QStringLiteral("KPop — Paused"),
      QStringLiteral("Left-click to resume · Right-click for Settings")
    );
  }
}
