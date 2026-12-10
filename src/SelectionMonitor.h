#pragma once

#include <QClipboard>
#include <QObject>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QTimer>

class ConfigManager;

class SelectionMonitor : public QObject
{
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.kde.kpop.Daemon")
  Q_PROPERTY(QString currentText READ currentText NOTIFY currentTextChanged)
  Q_PROPERTY(bool visible READ visible NOTIFY visibleChanged)

public:
  explicit SelectionMonitor(ConfigManager *configManager, QObject *parent = nullptr);

  QString currentText() const { return m_currentText; }
  bool visible() const { return m_visible; }
  bool isExcludedWindow() const;
  bool acceptsSelectionText(const QString &text) const;

public Q_SLOTS:
  // Invoked by kwin-helper/contents/code/main.js via callDBus
  void updatePointerContext(int x, int y, const QString &resourceClass);
  void triggerManually();
  void dismiss();

Q_SIGNALS:
  void currentTextChanged();
  void visibleChanged();
  void popupRequested(const QString &text, int cursorX, int cursorY);

private Q_SLOTS:
  void onClipboardChanged(QClipboard::Mode mode);
  void evaluateSelection();
  void applyConfig();

private:
  ConfigManager *m_config = nullptr;
  QTimer m_debounceTimer;
  QTimer m_autoDismissTimer;
  QString m_currentText;
  QString m_activeWindowClass;
  QPoint m_lastCursorPos{640, 360};
  QStringList m_excludedClasses;
  bool m_autoPopupEnabled = true;
  bool m_visible = false;
  int m_minChars = 2;
  int m_maxChars = 4000;
};
