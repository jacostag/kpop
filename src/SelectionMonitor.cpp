#include "SelectionMonitor.h"

#include "ConfigManager.h"

#include <KSystemClipboard>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QMimeData>

namespace {
QString defaultKlipperReader()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return QString();
  }

  QDBusInterface klipper(
    QStringLiteral("org.kde.klipper"),
    QStringLiteral("/klipper"),
    QStringLiteral("org.kde.klipper.klipper"),
    bus
  );
  if (!klipper.isValid()) {
    return QString();
  }
  klipper.setTimeout(300);

  const QDBusReply<QString> reply = klipper.call(QStringLiteral("getClipboardContents"));
  return reply.isValid() ? reply.value() : QString();
}
}

SelectionMonitor::SelectionMonitor(ConfigManager *configManager, QObject *parent)
  : QObject(parent)
  , m_config(configManager)
{
  m_gestureClock.start();

  m_debounceTimer.setSingleShot(true);
  connect(&m_debounceTimer, &QTimer::timeout, this, &SelectionMonitor::evaluateSelection);

  m_autoDismissTimer.setSingleShot(true);
  connect(&m_autoDismissTimer, &QTimer::timeout, this, &SelectionMonitor::dismiss);

  if (m_config) {
    connect(m_config, &ConfigManager::configReloaded, this, &SelectionMonitor::applyConfig);
  }
  applyConfig();
  seedObservedClipboard();

  // KSystemClipboard uses Wayland ext-data-control-v1 on KDE Plasma 6
  if (auto *clipboard = KSystemClipboard::instance()) {
    connect(
      clipboard,
      &KSystemClipboard::changed,
      this,
      &SelectionMonitor::onClipboardChanged
    );
  }
}

void SelectionMonitor::applyConfig()
{
  if (!m_config) {
    return;
  }
  const KPopSettings &s = m_config->settings();
  m_autoPopupEnabled = s.autoPopupEnabled;
  m_triggerMode = s.triggerMode;
  m_shakeToTrigger = s.shakeToTrigger;
  m_klipperFallbackEnabled = s.klipperFallback;
  m_minChars = s.minChars;
  m_maxChars = s.maxChars;
  m_dismissTimeoutMs = s.dismissTimeoutMs;
  m_allowedClasses = s.allowedWindowClasses;
  m_excludedClasses = s.excludedWindowClasses;
  m_debounceTimer.setInterval(s.debounceMs);
  if (m_dismissTimeoutMs > 0) {
    m_autoDismissTimer.setInterval(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
  if (!m_autoPopupEnabled
      || m_triggerMode == QStringLiteral("manual")
      || m_triggerMode == QStringLiteral("shake")) {
    m_debounceTimer.stop();
    if (!m_autoPopupEnabled) {
      dismiss();
    }
  }
}

QString SelectionMonitor::makeClipboardKey(const QString &text)
{
  return text.trimmed();
}

QString SelectionMonitor::readSystemClipboardText(QClipboard::Mode mode) const
{
  auto *clipboard = KSystemClipboard::instance();
  if (!clipboard) {
    return QString();
  }
  const QMimeData *mime = clipboard->mimeData(mode);
  return (mime && mime->hasText()) ? mime->text() : QString();
}

QString SelectionMonitor::readKlipperClipboard() const
{
  if (!m_klipperFallbackEnabled) {
    return QString();
  }
  return defaultKlipperReader();
}

void SelectionMonitor::seedObservedClipboard()
{
  QString initial = readSystemClipboardText(QClipboard::Selection);
  if (initial.trimmed().isEmpty()) {
    initial = readSystemClipboardText(QClipboard::Clipboard);
  }
  if (initial.trimmed().isEmpty()) {
    initial = readKlipperClipboard();
  }
  if (!initial.trimmed().isEmpty()) {
    m_lastObservedClipboardKey = makeClipboardKey(initial);
  }
}

void SelectionMonitor::recordObservedClipboard(const QString &text)
{
  const QString key = makeClipboardKey(text);
  if (!key.isEmpty()) {
    m_lastObservedClipboardKey = key;
  }
}

void SelectionMonitor::setHovered(bool hovered)
{
  if (m_hovered == hovered) {
    return;
  }
  m_hovered = hovered;
  if (m_hovered) {
    m_autoDismissTimer.stop();
  } else if (m_visible && m_dismissTimeoutMs > 0) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  }
}

QString SelectionMonitor::resolveSelectionCandidate(
  const QString &primaryText,
  const QString &clipboardText,
  bool allowDuplicate
) const
{
  const QString primaryKey = makeClipboardKey(primaryText);

  if (allowDuplicate) {
    if (!primaryKey.isEmpty()) {
      return primaryText;
    }
    if (!clipboardText.trimmed().isEmpty()) {
      return clipboardText;
    }
    const QString klipperText = readKlipperClipboard();
    if (!klipperText.trimmed().isEmpty()) {
      return klipperText;
    }
    return QString();
  }

  if (!primaryKey.isEmpty() && primaryKey != m_lastObservedClipboardKey) {
    return primaryText;
  }

  // Unfocused Wayland clients can return empty or stale clipboard text;
  // fall back to Klipper D-Bus when enabled.
  const QString klipperText = readKlipperClipboard();
  const QString klipperKey = makeClipboardKey(klipperText);
  if (!klipperKey.isEmpty() && klipperKey != m_lastObservedClipboardKey) {
    return klipperText;
  }

  return QString();
}

void SelectionMonitor::updatePointerContext(int x, int y, const QString &resourceClass)
{
  m_lastCursorPos = QPoint(x, y);
  const QString trimmed = resourceClass.trimmed();
  const bool isSelf = trimmed.compare(QStringLiteral("kpop"), Qt::CaseInsensitive) == 0
    || trimmed.compare(QStringLiteral("org.kde.kpop"), Qt::CaseInsensitive) == 0;

  if (m_activeWindowClass != trimmed) {
    m_activeWindowClass = trimmed;
    Q_EMIT activeWindowClassChanged();
  }

  if (m_visible) {
    if (!trimmed.isEmpty() && !isSelf && !m_popupWindowClass.isEmpty()
        && trimmed.compare(m_popupWindowClass, Qt::CaseInsensitive) != 0) {
      dismiss();
      return;
    }
    if (!m_hovered) {
      const int dx = x - m_popupAnchorPos.x();
      const int dy = y - m_popupAnchorPos.y();
      if (dx * dx + dy * dy > 250 * 250) {
        dismiss();
        return;
      }
    }
  }

  if (!trimmed.isEmpty() && !isSelf
      && !m_recentWindowClasses.contains(trimmed, Qt::CaseInsensitive)) {
    m_recentWindowClasses.prepend(trimmed);
    while (m_recentWindowClasses.size() > 25) {
      m_recentWindowClasses.removeLast();
    }
    Q_EMIT recentWindowClassesChanged();
  }
}

void SelectionMonitor::triggerFromShake(int x, int y, const QString &resourceClass)
{
  updatePointerContext(x, y, resourceClass);
  if (isShakeEnabled() && isWindowAllowed()) {
    triggerManually();
  }
}

bool SelectionMonitor::isShakeEnabled() const
{
  return m_autoPopupEnabled
    && (m_triggerMode == QStringLiteral("shake") || m_shakeToTrigger);
}

bool SelectionMonitor::acceptsTriggerMode(QClipboard::Mode mode) const
{
  if (!m_autoPopupEnabled
      || m_triggerMode == QStringLiteral("manual")
      || m_triggerMode == QStringLiteral("shake")) {
    return false;
  }
  if (m_triggerMode == QStringLiteral("copy")) {
    return mode == QClipboard::Clipboard;
  }
  if (m_triggerMode == QStringLiteral("both")) {
    return mode == QClipboard::Selection || mode == QClipboard::Clipboard;
  }
  return mode == QClipboard::Selection;
}

void SelectionMonitor::onClipboardChanged(QClipboard::Mode mode)
{
  if (!acceptsTriggerMode(mode)) {
    return;
  }
  if (mode == QClipboard::Selection && !m_selectionGestureActive) {
    m_selectionGestureActive = true;
    m_selectionStartPos = m_lastCursorPos;
    m_selectionStartTimeMs = m_gestureClock.elapsed();
  } else if (mode != QClipboard::Selection) {
    m_selectionGestureActive = false;
  }
  m_pendingMode = mode;
  m_debounceTimer.start();
}

bool SelectionMonitor::acceptsSelectionText(const QString &text) const
{
  const QString trimmed = text.trimmed();
  return trimmed.length() >= m_minChars && trimmed.length() <= m_maxChars;
}

void SelectionMonitor::evaluateSelection()
{
  const bool wasSelectionDrag = (m_pendingMode == QClipboard::Selection && m_selectionGestureActive);
  const QPoint dragStart = m_selectionStartPos;
  const qint64 dragElapsedMs = m_gestureClock.elapsed() - m_selectionStartTimeMs;
  m_selectionGestureActive = false;

  if (!isWindowAllowed()) {
    dismiss();
    return;
  }

  const QString triggeredText = readSystemClipboardText(m_pendingMode);
  const QString text = resolveSelectionCandidate(triggeredText, QString(), false);
  if (!acceptsSelectionText(text)) {
    return;
  }

  QPoint anchor = m_lastCursorPos;
  if (wasSelectionDrag && dragElapsedMs >= 0 && dragElapsedMs <= 4000) {
    const int dx = qAbs(m_lastCursorPos.x() - dragStart.x());
    const int dy = qAbs(m_lastCursorPos.y() - dragStart.y());
    if ((dx >= 8 || dy >= 8) && dx <= 1200 && dy <= 400) {
      anchor.setX((dragStart.x() + m_lastCursorPos.x()) / 2);
      anchor.setY(qMin(dragStart.y(), m_lastCursorPos.y()));
    }
  }

  m_lastObservedClipboardKey = makeClipboardKey(text);
  m_currentText = text;
  m_popupAnchorPos = anchor;
  m_popupWindowClass = m_activeWindowClass;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, anchor.x(), anchor.y());
  if (m_dismissTimeoutMs > 0 && !m_hovered) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
}

void SelectionMonitor::triggerManually()
{
  const QString primaryText = readSystemClipboardText(QClipboard::Selection);
  const QString clipboardText = readSystemClipboardText(QClipboard::Clipboard);
  triggerWithText(resolveSelectionCandidate(primaryText, clipboardText, true));
}

void SelectionMonitor::triggerWithText(const QString &text)
{
  if (text.trimmed().isEmpty()) {
    return;
  }

  m_lastObservedClipboardKey = makeClipboardKey(text);
  m_currentText = text;
  m_popupAnchorPos = m_lastCursorPos;
  m_popupWindowClass = m_activeWindowClass;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, m_lastCursorPos.x(), m_lastCursorPos.y());
  if (m_dismissTimeoutMs > 0 && !m_hovered) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
}

void SelectionMonitor::dismiss()
{
  if (!m_visible) {
    return;
  }
  m_autoDismissTimer.stop();
  m_hovered = false;
  m_visible = false;
  Q_EMIT visibleChanged();
}

void SelectionMonitor::setAutoPopupEnabled(bool enabled)
{
  if (m_config) {
    m_config->setAutoPopupEnabled(enabled);
  }
}

void SelectionMonitor::toggleAutoPopup()
{
  if (m_config) {
    m_config->setAutoPopupEnabled(!m_config->autoPopupEnabled());
  }
}

void SelectionMonitor::reloadConfig()
{
  if (m_config) {
    m_config->reload();
  }
}

void SelectionMonitor::runAction(const QString &actionId)
{
  if (actionId.trimmed().isEmpty()) {
    return;
  }
  QString text = m_currentText;
  if (text.trimmed().isEmpty()) {
    const QString primaryText = readSystemClipboardText(QClipboard::Selection);
    const QString clipboardText = readSystemClipboardText(QClipboard::Clipboard);
    text = resolveSelectionCandidate(primaryText, clipboardText, true);
  }
  if (!text.trimmed().isEmpty()) {
    Q_EMIT actionRequested(actionId, text);
  }
}

void SelectionMonitor::runActionOnText(const QString &actionId, const QString &text)
{
  if (actionId.trimmed().isEmpty() || text.trimmed().isEmpty()) {
    return;
  }
  Q_EMIT actionRequested(actionId, text);
}

void SelectionMonitor::openSettings()
{
  Q_EMIT openSettingsRequested();
}

void SelectionMonitor::quit()
{
  Q_EMIT quitRequested();
}

bool SelectionMonitor::isExcludedWindow() const
{
  return m_excludedClasses.contains(m_activeWindowClass, Qt::CaseInsensitive);
}

bool SelectionMonitor::isWindowAllowed() const
{
  if (!m_allowedClasses.isEmpty()
      && !m_allowedClasses.contains(m_activeWindowClass, Qt::CaseInsensitive)) {
    return false;
  }
  return !isExcludedWindow();
}
