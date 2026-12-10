#pragma once

#include <functional>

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

  void setKlipperReader(std::function<QString()> reader);
  QString resolveSelectionCandidate(
    const QString &primaryText,
    const QString &clipboardText,
    bool allowDuplicate
  ) const;
  QString lastObservedClipboardKey() const { return m_lastObservedClipboardKey; }
  bool isDismissTimerActive() const { return m_autoDismissTimer.isActive(); }

public Q_SLOTS:
  // Invoked by kwin-helper/contents/code/main.js via callDBus
  void updatePointerContext(int x, int y, const QString &resourceClass);
  void recordObservedClipboard(const QString &text);
  void setHovered(bool hovered);
  void triggerManually();
  void dismiss();
  void openSettings();

Q_SIGNALS:
  void currentTextChanged();
  void visibleChanged();
  void popupRequested(const QString &text, int cursorX, int cursorY);
  void openSettingsRequested();

private Q_SLOTS:
  void onClipboardChanged(QClipboard::Mode mode);
  void evaluateSelection();
  void applyConfig();

private:
  static QString makeClipboardKey(const QString &text);
  QString readSystemClipboardText(QClipboard::Mode mode) const;
  QString readKlipperClipboard() const;
  void seedObservedClipboard();

  ConfigManager *m_config = nullptr;
  std::function<QString()> m_klipperReader;
  QTimer m_debounceTimer;
  QTimer m_autoDismissTimer;
  QString m_currentText;
  QString m_lastObservedClipboardKey;
  QString m_activeWindowClass;
  QPoint m_lastCursorPos{640, 360};
  QStringList m_excludedClasses;
  bool m_autoPopupEnabled = true;
  bool m_klipperFallbackEnabled = true;
  bool m_hovered = false;
  bool m_visible = false;
  int m_dismissTimeoutMs = 6500;
  int m_minChars = 2;
  int m_maxChars = 4000;
};
