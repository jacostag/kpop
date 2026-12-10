#pragma once

#include <QObject>

class ConfigManager;
class SelectionMonitor;
class KStatusNotifierItem;
class QAction;
class QMenu;

class TrayController : public QObject
{
  Q_OBJECT

public:
  explicit TrayController(
    ConfigManager *configManager,
    SelectionMonitor *selectionMonitor,
    QObject *parent = nullptr
  );
  ~TrayController() override;

Q_SIGNALS:
  void openSettingsRequested();

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private Q_SLOTS:
  void syncState();

private:
  static bool isDarkPanelTheme();
  static QIcon loadTrayIcon(bool enabled, bool darkTheme);
  ConfigManager *m_config = nullptr;
  SelectionMonitor *m_monitor = nullptr;
  KStatusNotifierItem *m_sni = nullptr;
  QMenu *m_menu = nullptr;
  QAction *m_enabledAction = nullptr;
};
