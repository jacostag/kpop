#pragma once

#include <QClipboard>
#include <QElapsedTimer>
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
  Q_PROPERTY(QString activeWindowClass READ activeWindowClass NOTIFY activeWindowClassChanged)
  Q_PROPERTY(QStringList recentWindowClasses READ recentWindowClasses NOTIFY recentWindowClassesChanged)

public:
  explicit SelectionMonitor(ConfigManager *configManager, QObject *parent = nullptr);

  QString currentText() const { return m_currentText; }
  bool visible() const { return m_visible; }
  QString activeWindowClass() const { return m_activeWindowClass; }
  bool isExcludedWindow() const;
  bool isWindowAllowed() const;
  bool acceptsSelectionText(const QString &text) const;
  bool acceptsTriggerMode(QClipboard::Mode mode) const;
  bool isShakeEnabled() const;

public Q_SLOTS:
  // Invoked by kwin-helper/contents/code/main.js via callDBus
  void updatePointerContext(int x, int y, const QString &resourceClass);
  void triggerFromShake(int x, int y, const QString &resourceClass);
  void recordObservedClipboard(const QString &text);
  void setHovered(bool hovered);
  void triggerManually();
  void triggerWithText(const QString &text);
  void dismiss();
  void setAutoPopupEnabled(bool enabled);
  void toggleAutoPopup();
  void reloadConfig();
  void runAction(const QString &actionId);
  void runActionOnText(const QString &actionId, const QString &text);
  void openSettings();
  void quit();
  QStringList recentWindowClasses() const { return m_recentWindowClasses; }

Q_SIGNALS:
  void currentTextChanged();
  void visibleChanged();
  void activeWindowClassChanged();
  void recentWindowClassesChanged();
  void popupRequested(const QString &text, int cursorX, int cursorY);
  void actionRequested(const QString &actionId, const QString &text);
  void openSettingsRequested();
  void quitRequested();

private Q_SLOTS:
  void onClipboardChanged(QClipboard::Mode mode);
  void evaluateSelection();
  void applyConfig();

private:
  static QString makeClipboardKey(const QString &text);
  QString readSystemClipboardText(QClipboard::Mode mode) const;
  QString readKlipperClipboard() const;
  QString resolveSelectionCandidate(
    const QString &primaryText,
    const QString &clipboardText,
    bool allowDuplicate
  ) const;
  void seedObservedClipboard();

  ConfigManager *m_config = nullptr;
  QTimer m_debounceTimer;
  QTimer m_autoDismissTimer;
  QString m_currentText;
  QString m_lastObservedClipboardKey;
  QString m_activeWindowClass;
  QString m_popupWindowClass;
  QStringList m_recentWindowClasses;
  QPoint m_lastCursorPos{640, 360};
  QPoint m_popupAnchorPos{640, 360};
  QPoint m_selectionStartPos;
  QElapsedTimer m_gestureClock;
  qint64 m_selectionStartTimeMs = 0;
  bool m_selectionGestureActive = false;
  QStringList m_allowedClasses;
  QStringList m_excludedClasses;
  QString m_triggerMode = QStringLiteral("selection");
  QClipboard::Mode m_pendingMode = QClipboard::Selection;
  bool m_autoPopupEnabled = true;
  bool m_shakeToTrigger = false;
  bool m_klipperFallbackEnabled = true;
  bool m_hovered = false;
  bool m_visible = false;
  int m_dismissTimeoutMs = 6500;
  int m_minChars = 2;
  int m_maxChars = 4000;
};
